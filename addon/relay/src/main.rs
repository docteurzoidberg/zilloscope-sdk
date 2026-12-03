//! Zilloscope relay: an E1.31 proxy between the senders (cast service, pixel-cast, xLights, agents) and the displays.
//!
//! - receives E1.31 on UDP 5568 (unicast, and multicast if asked); each display has its own range of universes
//!   (config.rs), and packets of no display's range are ignored;
//! - arbitrates, per display, between the sources as the display does (arbiter.rs: priority, CID, termination,
//!   timeout), so that only one stream goes on to each;
//! - forwards the shown source's packets, unicast, to the display's targets (the device; its simulator), renumbered
//!   from the device's own universe, their termination packets included, and at most one packet per second and
//!   universe of each source kept out: the display then knows, as the relay does, the source that takes over at a
//!   handoff, and stays in its stream mode across it;
//! - assembles each display's frames and serves them over WebSocket (/ws/<display>, /ws for the first) to the Home
//!   Assistant cards (`relay:` option), which cannot receive UDP: a JSON hello `{"t":"relay","name","width",
//!   "height","active"}` at connection and at each start or end of a stream, then each frame as raw RGB (width x height x 3
//!   bytes), at most `max_fps` per second; a card that says `{"t":"frames","tagged":true}` gets each frame after a byte
//!   that tells what it is (0 the stream, 1 the paint mode's drawing), the others the frames alone;
//! - while a card shows a display's paint mode, fetches the drawing from the device's web channel and serves it to
//!   that card the same way (paint.rs; the card asks with `{"t":"watch","paint":true}`);
//! - keeps images for the displays' web pages, for the displays with the `gallery` option (gallery.rs);
//! - GET /status: what it receives and serves, per display.
//!
//! Bounded for a network it does not choose: 64 sources remembered per display (forgotten after 60 s of silence),
//! new ones logged once a second at most; 16 cards per display, pinged every 15 s and dropped after 45 s of silence;
//! the HTTP server's limits (http.rs); targets resolved after the ports are open, again every 5 s while one has no
//! address.
//!
//! Settings: /data/options.json (Home Assistant add-on; ZS_OPTIONS_FILE for another), then ZS_RELAY_* environment
//! variables (config.rs).

mod arbiter;
mod config;
mod gallery;
mod paint;
mod protocol;

// Shared with the cast (addon/common): E1.31 packets, the HTTP server with its limits, the log
use zilloscope_common::{e131, http, logging, shutdown_signal};

use std::collections::BTreeMap;
use std::net::{IpAddr, Ipv4Addr, SocketAddr};
use std::path::Path;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

use axum::Router;
use axum::body::Bytes;
use axum::extract::ws::{Message, WebSocket, WebSocketUpgrade};
use axum::extract::{ConnectInfo, Path as UrlPath, State};
use axum::http::{HeaderMap, header};
use axum::response::IntoResponse;
use axum::extract::DefaultBodyLimit;
use axum::routing::{any, get};
use serde_json::json;
use socket2::{Domain, Protocol, Socket, Type};
use tokio::net::UdpSocket;
use tokio::sync::watch;
use tokio::time::MissedTickBehavior;

use arbiter::{Arbiter, Decision};
use config::{Config, Display, split_target};
use logging::log;

struct Target {
    host: String,
    port: u16,
    address: Option<SocketAddr>,
    /// The last resolution failed with this error (logged once, until it resolves again).
    failing: Option<String>,
    /// Packets that could not be sent to it (an unreachable host, a network down), in all.
    send_failures: u64,
    /// The sends fail since this many packets: logged at the first, and when one goes through again.
    send_failing: u64,
}

/// A card's page host and the relay's, resolved to compare them: within this time.
const PAGE_RESOLVE_TIMEOUT: Duration = Duration::from_secs(2);
/// Pages of other machines whose refused cards are logged (once each).
const MAX_PAGES_LOGGED: usize = 16;
/// Packets refused by allowed_sources: logged at most this often.
const REFUSED_LOG_EVERY: Duration = Duration::from_secs(60);
/// A source kept out is forwarded at most this often per universe.
const KEPT_OUT_FORWARD_MS: u32 = 1000;
/// Sources remembered per display (the oldest heard is forgotten), and forgotten after this silence.
const MAX_SOURCES: usize = 64;
const SOURCE_FORGOTTEN: Duration = Duration::from_secs(60);
/// A new source is logged at most this often (the others counted in the next line).
const NEW_SOURCE_LOG_EVERY: Duration = Duration::from_secs(1);
/// Cards per display at once; their pings, the silence that drops one, the time a frame may take to go out.
const MAX_CARDS: usize = 16;
const CARD_PING: Duration = Duration::from_secs(15);
const CARD_SILENCE: Duration = Duration::from_secs(45);
const CARD_SEND_TIMEOUT: Duration = Duration::from_secs(10);
/// A card's messages are `{"t":"watch",…}`: a few bytes.
const CARD_MESSAGE_MAX: usize = 4096;
/// A name resolution gives up after this long; targets are resolved again every RESOLVE_EVERY, every RESOLVE_RETRY
/// while one has no address.
const RESOLVE_TIMEOUT: Duration = Duration::from_secs(5);
const RESOLVE_RETRY: Duration = Duration::from_secs(5);
const RESOLVE_EVERY: Duration = Duration::from_secs(60);

struct Source {
    cid: [u8; e131::CID_SIZE],
    address: IpAddr,
    /// As the packets carry it: copied only when it changes
    name: Vec<u8>,
    priority: u8,
    last_at: Instant,
}

#[derive(Default)]
struct Stats {
    packets: u64,   // shown
    forwarded: u64, // datagrams sent to the targets
    kept_out: u64,  // E1.31 of our universes that the arbitration did not show
    frames: u64,
}

#[derive(Default)]
struct Rate {
    packets: u64,
    frames: u64,
    pps: u64,
    fps: u64,
}

struct Inner {
    frame: Vec<u8>,
    dirty: bool,
    stats: Stats,
    rate: Rate,
    arbiter: Arbiter,
    sources: BTreeMap<[u8; e131::CID_SIZE], Source>, // by CID
    /// Per universe, when a packet of a source kept out was last forwarded.
    kept_out_forwarded: Vec<Option<u32>>,
    /// When a new source was last logged, and the new ones not logged since.
    new_source_logged: Option<Instant>,
    new_sources_untold: u32,
    shown_cid: Option<[u8; e131::CID_SIZE]>, // last source logged as taking over
    targets: Vec<Target>,
}

/// One display: its arbitration, its frame and its cards.
struct Lane {
    display: Display,
    last_universe: u16,
    inner: Mutex<Inner>,
    frames: watch::Sender<Bytes>,
    active: watch::Sender<bool>,
    cards: AtomicUsize,
    /// Cards showing the paint mode (paint.rs connects to the device while there are some), its drawing and whether
    /// the relay has it.
    paint_watchers: watch::Sender<usize>,
    paint_frames: watch::Sender<Bytes>,
    paint_live: watch::Sender<bool>,
    /// Why the relay has no drawing, or "" (said to the watching cards).
    paint_problem: watch::Sender<String>,
}

impl Lane {
    fn new(display: Display) -> Self {
        let lights = (display.width * display.height) as usize;
        let universes = e131::universe_count(lights);
        let targets = display
            .targets
            .iter()
            .map(|t| {
                let (host, port) = split_target(t);
                Target { host, port, address: None, failing: None, send_failures: 0, send_failing: 0 }
            })
            .collect();
        Self {
            last_universe: display.last_universe(),
            inner: Mutex::new(Inner {
                frame: vec![0; lights * 3],
                dirty: false,
                stats: Stats::default(),
                rate: Rate::default(),
                arbiter: Arbiter::new(display.universe, universes),
                sources: BTreeMap::new(),
                kept_out_forwarded: vec![None; universes],
                new_source_logged: None,
                new_sources_untold: 0,
                shown_cid: None,
                targets,
            }),
            frames: watch::channel(Bytes::new()).0,
            active: watch::channel(false).0,
            cards: AtomicUsize::new(0),
            paint_watchers: watch::channel(0).0,
            paint_frames: watch::channel(Bytes::new()).0,
            paint_live: watch::channel(false).0,
            paint_problem: watch::channel(String::new()).0,
            display,
        }
    }

    fn hello(&self, active: bool) -> String {
        json!({"t": "relay", "name": self.display.name, "width": self.display.width, "height": self.display.height,
            "active": active}).to_string()
    }
}

struct Shared {
    config: Config,
    start: Instant,
    lanes: Vec<Lane>,
    /// Not E1.31 data, or of no display's universes.
    ignored: std::sync::atomic::AtomicU64,
    /// From a machine allowed_sources does not list; and when that was last logged.
    refused: std::sync::atomic::AtomicU64,
    refused_logged: Mutex<Option<Instant>>,
    /// The pages whose cards were refused, logged once each.
    pages_refused: Mutex<Vec<String>>,
}

impl Shared {
    /// Milliseconds since the start, wrapping around (the arbiter's clock).
    fn now_ms(&self) -> u32 {
        self.start.elapsed().as_millis() as u32
    }

    /// A source is shown: it has neither terminated nor been silent for 2.5 s.
    fn active(&self, inner: &Inner) -> bool {
        inner.arbiter.live(self.now_ms())
    }

    fn lane(&self, name: Option<&str>) -> Option<&Lane> {
        match name {
            None => self.lanes.first(),
            Some(name) => self.lanes.iter().find(|lane| lane.display.slug() == config::slug(name)),
        }
    }
}

#[tokio::main(flavor = "current_thread")]
async fn main() {
    // ZS_OPTIONS_FILE: another options file, to try a configuration outside Home Assistant.
    let options_file = std::env::var("ZS_OPTIONS_FILE").unwrap_or_else(|_| "/data/options.json".into());
    let config = match Config::load(Path::new(&options_file), |name| std::env::var(name).ok()) {
        Ok(config) => config,
        Err(error) => {
            log(&format!("settings: {error}"));
            std::process::exit(2);
        }
    };
    let shared = Arc::new(Shared {
        start: Instant::now(),
        lanes: config.displays.iter().cloned().map(Lane::new).collect(),
        ignored: Default::default(),
        refused: Default::default(),
        refused_logged: Mutex::new(None),
        pages_refused: Mutex::new(Vec::new()),
        config,
    });

    let udp = match bind_udp(&shared) {
        Ok(udp) => udp,
        Err(error) => {
            log(&format!("udp: cannot listen on {}: {error}", shared.config.listen_port));
            std::process::exit(1);
        }
    };
    let out = UdpSocket::bind((Ipv4Addr::UNSPECIFIED, 0)).await.expect("udp: no socket to forward");
    let listener = match tokio::net::TcpListener::bind((Ipv4Addr::UNSPECIFIED, shared.config.ws_port)).await {
        Ok(listener) => listener,
        Err(error) => {
            log(&format!("http: cannot listen on {}: {error}", shared.config.ws_port));
            std::process::exit(1);
        }
    };
    let names: Vec<String> = shared.lanes.iter().map(|lane| format!("/ws/{}", lane.display.slug())).collect();
    log(&format!("WebSocket ws://0.0.0.0:{} {} (/ws: the first), status /status", shared.config.ws_port, names.join(" ")));

    tokio::spawn(receive(shared.clone(), udp, out));
    for index in 0..shared.lanes.len() {
        tokio::spawn(serve_frames(shared.clone(), index));
        tokio::spawn(paint::run(shared.clone(), index));
    }
    tokio::spawn(measure_rates(shared.clone()));
    // After the ports are open: a display that does not answer (.local, switched off) delays nothing
    tokio::spawn(keep_resolving(shared.clone()));

    let sources = shared.config.allowed_sources.clone();
    let app = Router::new()
        .route("/status", get(status))
        .route("/ws", get(websocket))
        .route("/ws/{display}", get(display_websocket))
        .route("/gallery/{display}", any(gallery::images).layer(DefaultBodyLimit::max(gallery::MAX_PNG + 1024)))
        .route("/gallery/{display}/{id}", any(gallery::image))
        .fallback(|| async { "Zilloscope relay: E1.31 proxy. WebSocket /ws/<display> (frames), GET /status.\n" })
        .with_state(shared);
    tokio::select! {
        _ = http::serve(listener, app, sources) => log("http: the server stopped"),
        _ = shutdown_signal() => log("stopping"),
    }
}


/* ---- targets: resolved in the background, not for every packet */

/// Resolves every target at once, each within RESOLVE_TIMEOUT; true when all have an address.
async fn resolve_targets(shared: &Shared) -> bool {
    let all = shared.lanes.iter().map(resolve_lane);
    futures_util::future::join_all(all).await.into_iter().all(|resolved| resolved)
}

async fn resolve_lane(lane: &Lane) -> bool {
    let wanted: Vec<(String, u16)> =
        lane.inner.lock().unwrap().targets.iter().map(|t| (t.host.clone(), t.port)).collect();
    let lookups = wanted.iter().map(|(host, port)| async move {
        match tokio::time::timeout(RESOLVE_TIMEOUT, tokio::net::lookup_host((host.as_str(), *port))).await {
            Ok(Ok(addresses)) => addresses.into_iter().find(SocketAddr::is_ipv4).ok_or("no IPv4 address".to_string()),
            Ok(Err(error)) => Err(error.to_string()),
            Err(_) => Err(format!("no answer within {} s", RESOLVE_TIMEOUT.as_secs())),
        }
    });
    let found = futures_util::future::join_all(lookups).await;
    let mut inner = lane.inner.lock().unwrap();
    let mut resolved = true;
    for (target, found) in inner.targets.iter_mut().zip(found) {
        match found {
            Ok(address) => {
                if target.address != Some(address) || target.failing.is_some() {
                    log(&format!("target {}:{} -> {}", target.host, target.port, address.ip()));
                }
                target.address = Some(address);
                target.failing = None;
            }
            Err(error) => {
                // Logged when it starts failing, not at every try (the error may change from one try to the next:
                // no answer, then no address); the last address found is kept
                if target.failing.is_none() {
                    log(&format!("target {}: {error} (tried again every {} s)", target.host, RESOLVE_RETRY.as_secs()));
                }
                target.failing = Some(error);
                resolved = resolved && target.address.is_some();
            }
        }
    }
    resolved
}

async fn keep_resolving(shared: Arc<Shared>) {
    loop {
        let resolved = resolve_targets(&shared).await;
        tokio::time::sleep(if resolved { RESOLVE_EVERY } else { RESOLVE_RETRY }).await;
    }
}

/* ---- E1.31 in and out */

fn bind_udp(shared: &Shared) -> std::io::Result<UdpSocket> {
    let config = &shared.config;
    let socket = Socket::new(Domain::IPV4, Type::DGRAM, Some(Protocol::UDP))?;
    socket.set_reuse_address(true)?;
    socket.bind(&SocketAddr::from((Ipv4Addr::UNSPECIFIED, config.listen_port)).into())?;
    socket.set_nonblocking(true)?;
    let udp = UdpSocket::from_std(socket.into())?;
    let (mut joined, mut wanted, mut refused) = (0, 0, None);
    if config.multicast {
        for lane in &shared.lanes {
            for u in lane.display.universe..=lane.last_universe {
                let group = Ipv4Addr::new(239, 255, (u >> 8) as u8, (u & 255) as u8);
                wanted += 1;
                match udp.join_multicast_v4(group, Ipv4Addr::UNSPECIFIED) {
                    Ok(()) => joined += 1,
                    Err(error) => refused = refused.or(Some(error)), // unicast still works
                }
            }
        }
    }
    log(&format!(
        "E1.31 on UDP {}{}",
        config.listen_port,
        if config.multicast { format!(", multicast groups joined: {joined} of {wanted}") } else { String::new() },
    ));
    if let Some(error) = refused {
        // Linux allows 20 groups per socket by default (net.ipv4.igmp_max_memberships); without a multicast route,
        // none: the universes left out receive nothing from a multicast sender
        log(&format!(
            "warning: {} multicast group(s) not joined ({error}): their universes get only unicast \
             (net.ipv4.igmp_max_memberships, or a multicast route)",
            wanted - joined
        ));
    }
    for lane in &shared.lanes {
        let display = &lane.display;
        let targets: Vec<String> =
            lane.inner.lock().unwrap().targets.iter().map(|t| format!("{}:{}", t.host, t.port)).collect();
        log(&format!(
            "{}: universes {}-{} ({}x{}), forwarding to {}{}",
            display.name,
            display.universe,
            lane.last_universe,
            display.width,
            display.height,
            if targets.is_empty() { "nobody".to_string() } else { targets.join(", ") },
            if display.device_universe != display.universe {
                format!(" from universe {}", display.device_universe)
            } else {
                String::new()
            }
        ));
    }
    Ok(udp)
}

async fn receive(shared: Arc<Shared>, udp: UdpSocket, out: UdpSocket) {
    let mut buffer = [0u8; 1500];
    let mut renumbered = Vec::with_capacity(1500);
    let mut destinations: Vec<(usize, SocketAddr)> = Vec::new(); // target index, address
    loop {
        let (length, remote) = match udp.recv_from(&mut buffer).await {
            Ok(received) => received,
            Err(error) => {
                log(&format!("udp: {error}"));
                continue;
            }
        };
        let packet = &buffer[..length];
        destinations.clear();
        if !shared.config.allowed_sources.permits(remote.ip()) {
            let refused = shared.refused.fetch_add(1, Ordering::Relaxed) + 1;
            let mut logged = shared.refused_logged.lock().unwrap();
            if logged.is_none_or(|at| at.elapsed() >= REFUSED_LOG_EVERY) {
                *logged = Some(Instant::now());
                log(&format!("udp: packets from {} refused (allowed_sources); {refused} in all", remote.ip()));
            }
            continue;
        }
        let Some((index, data)) =
            e131::parse(packet).and_then(|d| shared.config.display_of(d.universe).map(|index| (index, d)))
        else {
            shared.ignored.fetch_add(1, Ordering::Relaxed);
            continue;
        };
        let lane = &shared.lanes[index];
        let display = &lane.display;
        {
            let now_ms = shared.now_ms();
            let mut guard = lane.inner.lock().unwrap();
            let inner = &mut *guard;
            let now = Instant::now();
            if !inner.sources.contains_key(&data.cid) {
                if inner.sources.len() >= MAX_SOURCES {
                    let oldest = inner.sources.iter().min_by_key(|(_, s)| s.last_at).map(|(cid, _)| *cid);
                    inner.sources.remove(&oldest.expect("a source"));
                }
                if inner.new_source_logged.is_none_or(|at| now - at >= NEW_SOURCE_LOG_EVERY) {
                    let name = data.name();
                    let shown = if name.is_empty() { "no name" } else { &name };
                    let untold = std::mem::take(&mut inner.new_sources_untold);
                    log(&format!(
                        "{}: stream from {} ({shown}, priority {}, CID {}){}",
                        display.name,
                        remote.ip(),
                        data.priority,
                        hex(&data.cid),
                        if untold > 0 { format!("; {untold} other new source(s) not logged") } else { String::new() }
                    ));
                    inner.new_source_logged = Some(now);
                } else {
                    inner.new_sources_untold += 1;
                }
                let source = Source { cid: data.cid, address: remote.ip(), name: Vec::new(), priority: 0, last_at: now };
                inner.sources.insert(data.cid, source);
            }
            let source = inner.sources.get_mut(&data.cid).expect("just inserted");
            source.address = remote.ip();
            if source.name != data.source {
                source.name.clear();
                source.name.extend_from_slice(data.source);
            }
            source.priority = data.priority;
            source.last_at = now;
            match inner.arbiter.decide(&data, now_ms) {
                Decision::Ignore => {
                    inner.stats.kept_out += 1;
                    continue;
                }
                Decision::KeptOut => {
                    // At most one per second and universe, whatever the sources (each could have its own CID)
                    inner.stats.kept_out += 1;
                    let last = &mut inner.kept_out_forwarded[(data.universe - display.universe) as usize];
                    if last.is_some_and(|at| now_ms.wrapping_sub(at) < KEPT_OUT_FORWARD_MS) {
                        continue;
                    }
                    *last = Some(now_ms);
                }
                Decision::Ended => {}
                decision => {
                    let take_over = decision == Decision::TakeOver;
                    e131::apply(&data, display.universe, &mut inner.frame, take_over);
                    inner.stats.packets += 1;
                    inner.dirty = true;
                    if take_over && inner.shown_cid != Some(data.cid) {
                        inner.shown_cid = Some(data.cid);
                        log(&format!(
                            "{}: source {} (priority {}) is shown",
                            display.name,
                            source_label(&data.name()),
                            data.priority
                        ));
                    }
                }
            }
            destinations.extend(inner.targets.iter().enumerate().filter_map(|(i, t)| t.address.map(|a| (i, a))));
        }
        // Renumbered from the device's own universe when it differs from the display's input range.
        let outgoing = if display.device_universe == display.universe {
            packet
        } else {
            let universe = data.universe - display.universe + display.device_universe;
            renumbered.clear();
            renumbered.extend_from_slice(packet);
            e131::set_universe(&mut renumbered, universe);
            &renumbered[..]
        };
        for &(target, destination) in &destinations {
            let sent = out.send_to(outgoing, destination).await;
            let mut inner = lane.inner.lock().unwrap();
            if sent.is_ok() {
                inner.stats.forwarded += 1;
            }
            if let Some(target) = inner.targets.get_mut(target)
                && let Some(line) = send_outcome(target, sent.err())
            {
                log(&format!("{}: {line}", display.name));
            }
        }
    }
}

/// Counts a send to `target`; the line to log when its sends start failing, or go through again.
fn send_outcome(target: &mut Target, error: Option<std::io::Error>) -> Option<String> {
    let name = format!("{}:{}", target.host, target.port);
    match error {
        Some(error) => {
            target.send_failures += 1;
            target.send_failing += 1;
            (target.send_failing == 1).then(|| format!("cannot send to {name}: {error}"))
        }
        None if target.send_failing > 0 => {
            let failed = std::mem::take(&mut target.send_failing);
            Some(format!("{name} reached again, after {failed} packet(s) not sent"))
        }
        None => None,
    }
}

fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

fn source_label(name: &str) -> &str {
    if name.is_empty() { "without a name" } else { name }
}

/* ---- frames to the cards */

async fn serve_frames(shared: Arc<Shared>, index: usize) {
    let lane = &shared.lanes[index];
    let mut every = tokio::time::interval(Duration::from_secs_f64(1.0 / shared.config.max_fps as f64));
    every.set_missed_tick_behavior(MissedTickBehavior::Skip);
    let mut was_active = false;
    loop {
        every.tick().await;
        let mut inner = lane.inner.lock().unwrap();
        inner.arbiter.expire(shared.now_ms()); // each frame: a source gone without its end packet stays gone
        let active = shared.active(&inner);
        if active != was_active {
            was_active = active;
            log(&format!("{}: stream {}", lane.display.name, if active { "started" } else { "stopped" }));
            lane.active.send_replace(active);
        }
        // Copied only for a card that listens: the frame stays to send (dirty) until one comes
        if !inner.dirty || lane.frames.receiver_count() == 0 {
            continue;
        }
        inner.dirty = false;
        inner.stats.frames += 1;
        lane.frames.send_replace(Bytes::copy_from_slice(&inner.frame));
    }
}

/// /ws: the first display's frames (cards of a single display relay).
async fn websocket(
    upgrade: WebSocketUpgrade,
    State(shared): State<Arc<Shared>>,
    ConnectInfo(remote): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
) -> axum::response::Response {
    accept_card(upgrade, shared, 0, remote, &headers).await
}

/// /ws/<display>: that display's frames.
async fn display_websocket(
    upgrade: WebSocketUpgrade,
    UrlPath(name): UrlPath<String>,
    State(shared): State<Arc<Shared>>,
    ConnectInfo(remote): ConnectInfo<SocketAddr>,
    headers: HeaderMap,
) -> axum::response::Response {
    let Some(index) = shared.lane(Some(&name)).map(|lane| shared.lanes.iter().position(|l| std::ptr::eq(l, lane)).unwrap())
    else {
        return (axum::http::StatusCode::NOT_FOUND, format!("no display named {name}\n")).into_response();
    };
    accept_card(upgrade, shared, index, remote, &headers).await
}

/// A card's WebSocket: MAX_CARDS per display, small messages.
async fn accept_card(
    upgrade: WebSocketUpgrade,
    shared: Arc<Shared>,
    index: usize,
    remote: SocketAddr,
    headers: &HeaderMap,
) -> axum::response::Response {
    if let Some(origin) = refused_page(&shared.lanes[index], headers).await {
        let mut logged = shared.pages_refused.lock().unwrap();
        if !logged.contains(&origin) && logged.len() < MAX_PAGES_LOGGED {
            log(&format!("{}: a card of the page {origin} refused (another machine's page)", shared.lanes[index].display.name));
            logged.push(origin);
        }
        return (axum::http::StatusCode::FORBIDDEN, "a page of another machine\n").into_response();
    }
    if shared.lanes[index].cards.load(Ordering::SeqCst) >= MAX_CARDS {
        let message = format!("{MAX_CARDS} cards already watch this display\n");
        return (axum::http::StatusCode::SERVICE_UNAVAILABLE, message).into_response();
    }
    upgrade
        .max_message_size(CARD_MESSAGE_MAX)
        .max_frame_size(CARD_MESSAGE_MAX)
        .on_upgrade(move |socket| card(socket, shared, index, remote))
        .into_response()
}

/// The origin of a page that may not watch the display's frames, None when it may. A client without an Origin (not
/// a browser) may; so may the display's own page (gallery::page_hosts), and a page of this machine: one whose host
/// is the one the request came to, or resolves to one of its addresses (Home Assistant opened by another of its
/// names, or by its address). A page of another site, opened in a browser of the network, may not follow what the
/// display shows.
async fn refused_page(lane: &Lane, headers: &HeaderMap) -> Option<String> {
    let origin = headers.get(header::ORIGIN).and_then(|value| value.to_str().ok())?;
    let host = gallery::origin_host(origin);
    let asked = headers.get(header::HOST).and_then(|value| value.to_str().ok()).and_then(|h| gallery::origin_host(&format!("http://{h}")));
    let allowed = match (host, asked) {
        (Some(host), _) if gallery::page_hosts(lane).contains(&host) => true,
        (Some(host), Some(asked)) => host == asked || same_machine(&host, &asked).await,
        _ => false,
    };
    (!allowed).then(|| origin.to_string())
}

/// Whether two host names (or addresses) share an address, each resolved within PAGE_RESOLVE_TIMEOUT.
async fn same_machine(one: &str, other: &str) -> bool {
    async fn addresses(host: &str) -> Vec<IpAddr> {
        let found = tokio::time::timeout(PAGE_RESOLVE_TIMEOUT, tokio::net::lookup_host((host, 0))).await;
        found.ok().and_then(Result::ok).map(|all| all.map(|a| a.ip()).collect()).unwrap_or_default()
    }
    let (one, other) = tokio::join!(addresses(one), addresses(other));
    one.iter().any(|address| other.contains(address))
}

/// Sends to a card within CARD_SEND_TIMEOUT: false when it failed or took too long (the card is dropped).
async fn send(socket: &mut WebSocket, message: Message) -> bool {
    matches!(tokio::time::timeout(CARD_SEND_TIMEOUT, socket.send(message)).await, Ok(Ok(())))
}

/// One card: the latest frame only, so that a slow card gets fewer frames instead of a growing queue. A card that
/// shows the paint mode says so (`{"t":"watch","paint":true}`, false when it no longer does): it then gets the
/// drawing (paint.rs), after `{"t":"paint","live":true}`. Pinged every CARD_PING: a card that has said nothing (nor
/// answered a ping) for CARD_SILENCE is gone (a tablet off the Wi-Fi does not close its connection), and so is one
/// that takes more than CARD_SEND_TIMEOUT to take a message.
async fn card(mut socket: WebSocket, shared: Arc<Shared>, index: usize, remote: SocketAddr) {
    let lane = &shared.lanes[index];
    let connected = lane.cards.fetch_add(1, Ordering::SeqCst) + 1;
    log(&format!("{}: card connected from {} ({connected} connected)", lane.display.name, remote.ip()));
    let mut frames = lane.frames.subscribe();
    let mut active = lane.active.subscribe();
    let mut paint_frames = lane.paint_frames.subscribe();
    let mut paint_live = lane.paint_live.subscribe();
    let mut paint_problem = lane.paint_problem.subscribe();
    let mut watching = false;
    let mut tagged = false; // the card reads the byte that says what a frame is
    let mut told_live = false; // the last paint state sent: the drawing only after live, as the card expects
    let mut ping = tokio::time::interval(CARD_PING);
    ping.tick().await;
    let mut heard = Instant::now();
    let mut why = "left";
    frames.mark_unchanged();
    let hello = lane.hello(*active.borrow_and_update());
    if send(&mut socket, Message::Text(hello.into())).await {
        loop {
            tokio::select! {
                changed = frames.changed() => {
                    if changed.is_err() { break; }
                    let frame = frames.borrow_and_update().clone();
                    if !send(&mut socket, binary(STREAM_FRAME, &frame, tagged)).await { why = "too slow"; break; }
                }
                changed = active.changed() => {
                    if changed.is_err() { break; }
                    let hello = lane.hello(*active.borrow_and_update());
                    if !send(&mut socket, Message::Text(hello.into())).await { why = "too slow"; break; }
                }
                changed = paint_live.changed(), if watching => {
                    if changed.is_err() { break; }
                    let live = *paint_live.borrow_and_update();
                    if live == told_live { continue; }
                    told_live = live;
                    let hello = paint_hello(live, &paint_problem.borrow_and_update());
                    if !send(&mut socket, Message::Text(hello.into())).await { why = "too slow"; break; }
                }
                changed = paint_problem.changed(), if watching => {
                    if changed.is_err() { break; }
                    let hello = paint_hello(told_live, &paint_problem.borrow_and_update());
                    if !send(&mut socket, Message::Text(hello.into())).await { why = "too slow"; break; }
                }
                changed = paint_frames.changed(), if watching => {
                    if changed.is_err() { break; }
                    let frame = paint_frames.borrow_and_update().clone();
                    if frame.is_empty() || !*lane.paint_live.borrow() { continue; }
                    if !told_live {
                        told_live = true;
                        if !send(&mut socket, Message::Text(paint_hello(true, "").into())).await { why = "too slow"; break; }
                    }
                    if !send(&mut socket, binary(PAINT_FRAME, &frame, tagged)).await { why = "too slow"; break; }
                }
                _ = ping.tick() => {
                    if heard.elapsed() >= CARD_SILENCE { why = "silent"; break; }
                    if !send(&mut socket, Message::Ping(Bytes::new())).await { why = "too slow"; break; }
                }
                message = socket.recv() => {
                    heard = Instant::now();
                    match message {
                        None | Some(Err(_)) | Some(Ok(Message::Close(_))) => break,
                        Some(Ok(Message::Text(text))) => {
                            if frames_request(&text) { tagged = true; continue; }
                            let Some(wanted) = watch_request(&text) else { continue };
                            if wanted == watching { continue; }
                            watching = wanted;
                            lane.paint_watchers.send_modify(|count| if wanted { *count += 1 } else { *count -= 1 });
                            if wanted {
                                // What the relay already has, at once
                                let live = *paint_live.borrow_and_update();
                                let frame = paint_frames.borrow_and_update().clone();
                                told_live = live;
                                let hello = paint_hello(live, &paint_problem.borrow_and_update());
                                if !send(&mut socket, Message::Text(hello.into())).await { why = "too slow"; break; }
                                if live && !frame.is_empty() && !send(&mut socket, binary(PAINT_FRAME, &frame, tagged)).await {
                                    why = "too slow";
                                    break;
                                }
                            }
                        }
                        Some(Ok(_)) => {} // pong, binary
                    }
                }
            }
        }
    }
    if watching {
        lane.paint_watchers.send_modify(|count| *count -= 1);
    }
    let connected = lane.cards.fetch_sub(1, Ordering::SeqCst) - 1;
    log(&format!("{}: card {why} ({connected} connected)", lane.display.name));
}

/// `{"t":"watch","paint":<bool>}` from a card.
fn watch_request(text: &str) -> Option<bool> {
    let message: serde_json::Value = serde_json::from_str(text).ok()?;
    (message["t"] == "watch").then(|| message["paint"].as_bool()).flatten()
}

/// `{"t":"frames","tagged":true}` from a card: it reads the byte before each frame.
fn frames_request(text: &str) -> bool {
    serde_json::from_str::<serde_json::Value>(text).is_ok_and(|m| m["t"] == "frames" && m["tagged"] == true)
}

/// The first byte of a frame to a card that reads it: what the frame is.
const STREAM_FRAME: u8 = 0;
const PAINT_FRAME: u8 = 1;

/// A frame to a card: after the byte that says what it is if the card reads it, alone otherwise.
fn binary(kind: u8, frame: &Bytes, tagged: bool) -> Message {
    if !tagged {
        return Message::Binary(frame.clone());
    }
    let mut data = Vec::with_capacity(frame.len() + 1);
    data.push(kind);
    data.extend_from_slice(frame);
    Message::Binary(data.into())
}

fn paint_hello(live: bool, problem: &str) -> String {
    if problem.is_empty() {
        json!({"t": "paint", "live": live}).to_string()
    } else {
        json!({"t": "paint", "live": live, "problem": problem}).to_string()
    }
}

/* ---- status */

async fn measure_rates(shared: Arc<Shared>) {
    let mut every = tokio::time::interval(Duration::from_secs(1));
    let mut at = Instant::now();
    loop {
        every.tick().await;
        let seconds = at.elapsed().as_secs_f64().max(0.001);
        at = Instant::now();
        for lane in &shared.lanes {
            let mut inner = lane.inner.lock().unwrap();
            inner.sources.retain(|_, source| source.last_at.elapsed() < SOURCE_FORGOTTEN);
            let (packets, frames) = (inner.stats.packets, inner.stats.frames);
            inner.rate.pps = ((packets - inner.rate.packets) as f64 / seconds).round() as u64;
            inner.rate.fps = ((frames - inner.rate.frames) as f64 / seconds).round() as u64;
            inner.rate.packets = packets;
            inner.rate.frames = frames;
        }
    }
}

async fn status(State(shared): State<Arc<Shared>>) -> impl IntoResponse {
    let displays: Vec<_> = shared.lanes.iter().map(|lane| lane_status(&shared, lane)).collect();
    // One display: its fields at the top level too, as the older single display relay served them.
    let mut body = match &displays[..] {
        [only] => only.clone(),
        _ => json!({}),
    };
    body["displays"] = json!(displays);
    body["ignored"] = json!(shared.ignored.load(Ordering::Relaxed));
    body["refused"] = json!(shared.refused.load(Ordering::Relaxed));
    (
        // No CORS header: a page of another site cannot read the sources' CIDs (enough to cut their stream)
        [(header::CONTENT_TYPE, "application/json")],
        serde_json::to_string_pretty(&body).unwrap_or_default(),
    )
}

fn lane_status(shared: &Shared, lane: &Lane) -> serde_json::Value {
    let inner = lane.inner.lock().unwrap();
    let display = &lane.display;
    json!({
        "name": display.name,
        "ws": format!("/ws/{}", display.slug()),
        "active": shared.active(&inner),
        "width": display.width,
        "height": display.height,
        "universes": [display.universe, lane.last_universe],
        "device_universe": display.device_universe,
        "gallery": display.gallery,
        "paint": json!({"watchers": *lane.paint_watchers.borrow(), "live": *lane.paint_live.borrow(),
            "problem": *lane.paint_problem.borrow(),
            "web": display.web_address().map(|(host, port)| format!("{host}:{port}"))}),
        "packets_per_second": inner.rate.pps,
        "frames_per_second": inner.rate.fps,
        "packets": inner.stats.packets,
        "forwarded": inner.stats.forwarded,
        "kept_out": inner.stats.kept_out,
        "sources": inner.sources.iter().map(|(cid, s)| json!({
            "cid": hex(cid),
            "address": s.address.to_string(),
            "name": String::from_utf8_lossy(&s.name),
            "priority": s.priority,
            "shown": inner.arbiter.shows(&s.cid, shared.now_ms()),
            "seconds_ago": s.last_at.elapsed().as_secs_f64().round() as u64,
        })).collect::<Vec<_>>(),
        "targets": inner.targets.iter().map(|t| json!({
            "target": format!("{}:{}", t.host, t.port),
            "address": t.address.map(|a| a.ip().to_string()),
            "send_failures": t.send_failures,
        })).collect::<Vec<_>>(),
        "cards": lane.cards.load(Ordering::SeqCst),
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn frames_tagged_for_the_cards_that_ask() {
        assert!(frames_request(r#"{"t":"frames","tagged":true}"#));
        assert!(!frames_request(r#"{"t":"frames","tagged":false}"#));
        assert!(!frames_request(r#"{"t":"watch","paint":true}"#));
        assert!(!frames_request("not json"));
        let frame = Bytes::from_static(&[7, 8, 9]);
        assert_eq!(binary(PAINT_FRAME, &frame, true), Message::Binary(Bytes::from_static(&[1, 7, 8, 9])));
        assert_eq!(binary(STREAM_FRAME, &frame, true), Message::Binary(Bytes::from_static(&[0, 7, 8, 9])));
        assert_eq!(binary(PAINT_FRAME, &frame, false), Message::Binary(frame.clone()), "an older card: the frame alone");
    }

    #[tokio::test]
    async fn cards_of_other_machines_pages_refused() {
        let display = Display { name: "Zillo".into(), targets: vec!["zillominee.local".into()], ..Display::default() };
        let lane = Lane::new(display);
        let headers = |origin: Option<&str>, host: &str| {
            let mut headers = HeaderMap::new();
            headers.insert(header::HOST, host.parse().unwrap());
            if let Some(origin) = origin {
                headers.insert(header::ORIGIN, origin.parse().unwrap());
            }
            headers
        };
        let refused = |origin, host| {
            let headers = headers(origin, host);
            let lane = &lane;
            async move { refused_page(lane, &headers).await }
        };
        assert_eq!(refused(None, "ha.local:8771").await, None, "not a browser");
        assert_eq!(refused(Some("http://ha.local:8123"), "ha.local:8771").await, None, "Home Assistant's page");
        assert_eq!(refused(Some("http://127.0.0.1:8123"), "localhost:8771").await, None, "another name of the machine");
        assert_eq!(refused(Some("http://zillominee.local"), "ha.local:8771").await, None, "the display's page");
        assert_eq!(refused(Some("http://[::1]:8123"), "[::1]:8771").await, None);
        let foreign = refused(Some("https://evil.example"), "127.0.0.1:8771").await;
        assert_eq!(foreign.as_deref(), Some("https://evil.example"));
        assert!(refused(Some("null"), "ha.local:8771").await.is_some(), "a page without an origin of its own");
    }

    #[test]
    fn send_failures_logged_when_they_start_and_end() {
        let mut target =
            Target { host: "dev.local".into(), port: 5568, address: None, failing: None, send_failures: 0, send_failing: 0 };
        let unreachable = || Some(std::io::Error::from(std::io::ErrorKind::HostUnreachable));
        assert_eq!(send_outcome(&mut target, None), None);
        let first = send_outcome(&mut target, unreachable()).expect("the first failure is logged");
        assert!(first.starts_with("cannot send to dev.local:5568: "), "{first}");
        assert_eq!(send_outcome(&mut target, unreachable()), None, "not the next ones");
        assert_eq!(send_outcome(&mut target, None).as_deref(), Some("dev.local:5568 reached again, after 2 packet(s) not sent"));
        assert_eq!(send_outcome(&mut target, None), None);
        assert_eq!((target.send_failures, target.send_failing), (2, 0));
    }

    #[test]
    fn paint_state_with_its_problem() {
        assert_eq!(paint_hello(true, ""), r#"{"live":true,"t":"paint"}"#);
        let told: serde_json::Value = serde_json::from_str(&paint_hello(false, "protocol version 1")).unwrap();
        assert_eq!(told, json!({"t": "paint", "live": false, "problem": "protocol version 1"}));
        assert_eq!(watch_request(r#"{"t":"watch","paint":true}"#), Some(true));
    }
}
