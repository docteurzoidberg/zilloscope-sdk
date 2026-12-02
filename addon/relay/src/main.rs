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
//!   Assistant cards (`relay:` option), which cannot receive UDP: a JSON hello `{"t":"relay","width","height",
//!   "active"}` at connection and at each start or end of a stream, then each frame as raw RGB (width x height x 3
//!   bytes), at most `max_fps` per second;
//! - while a card shows a display's paint mode, fetches the drawing from the device's web channel and serves it to
//!   that card the same way (paint.rs; the card asks with `{"t":"watch","paint":true}`);
//! - keeps images for the displays' web pages, for the displays with the `gallery` option (gallery.rs);
//! - GET /status: what it receives and serves, per display.
//!
//! Settings: /data/options.json (Home Assistant add-on; ZS_OPTIONS_FILE for another), then ZS_RELAY_* environment
//! variables (config.rs).

mod arbiter;
mod config;
mod e131;
mod gallery;
mod logging;
mod paint;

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
use axum::http::header;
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
}

/// A source kept out is forwarded at most this often per universe.
const KEPT_OUT_FORWARD_MS: u32 = 1000;

struct Source {
    cid: [u8; e131::CID_SIZE],
    /// Per universe, when a packet of this source kept out was last forwarded.
    kept_out_forwarded: Vec<Option<u32>>,
    address: IpAddr,
    name: String,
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
    sources: BTreeMap<String, Source>, // by CID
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
                Target { host, port, address: None }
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
                shown_cid: None,
                targets,
            }),
            frames: watch::channel(Bytes::new()).0,
            active: watch::channel(false).0,
            cards: AtomicUsize::new(0),
            paint_watchers: watch::channel(0).0,
            paint_frames: watch::channel(Bytes::new()).0,
            paint_live: watch::channel(false).0,
            display,
        }
    }

    fn hello(&self, active: bool) -> String {
        json!({"t": "relay", "width": self.display.width, "height": self.display.height, "active": active}).to_string()
    }
}

struct Shared {
    config: Config,
    start: Instant,
    lanes: Vec<Lane>,
    /// Not E1.31 data, or of no display's universes.
    ignored: std::sync::atomic::AtomicU64,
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
        config,
    });

    resolve_targets(&shared).await;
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
    tokio::spawn(keep_resolving(shared.clone()));

    let app = Router::new()
        .route("/status", get(status))
        .route("/ws", get(websocket))
        .route("/ws/{display}", get(display_websocket))
        .route("/gallery/{display}", any(gallery::images).layer(DefaultBodyLimit::max(gallery::MAX_PNG + 1024)))
        .route("/gallery/{display}/{id}", any(gallery::image))
        .fallback(|| async { "Zilloscope relay: E1.31 proxy. WebSocket /ws/<display> (frames), GET /status.\n" })
        .with_state(shared);
    let server = axum::serve(listener, app.into_make_service_with_connect_info::<SocketAddr>());
    tokio::select! {
        result = server => if let Err(error) = result { log(&format!("http: {error}")); },
        _ = shutdown_signal() => log("stopping"),
    }
}

async fn shutdown_signal() {
    let mut terminate = tokio::signal::unix::signal(tokio::signal::unix::SignalKind::terminate()).expect("SIGTERM");
    tokio::select! {
        _ = tokio::signal::ctrl_c() => {},
        _ = terminate.recv() => {},
    }
}

/* ---- targets: resolved once a minute, not for every packet */

async fn resolve_targets(shared: &Shared) {
    for lane in &shared.lanes {
        resolve_lane(lane).await;
    }
}

async fn resolve_lane(lane: &Lane) {
    let wanted: Vec<(String, u16)> =
        lane.inner.lock().unwrap().targets.iter().map(|t| (t.host.clone(), t.port)).collect();
    for (index, (host, port)) in wanted.into_iter().enumerate() {
        let found = match tokio::net::lookup_host((host.as_str(), port)).await {
            Ok(addresses) => addresses.into_iter().find(SocketAddr::is_ipv4).ok_or("no IPv4 address".to_string()),
            Err(error) => Err(error.to_string()),
        };
        let mut inner = lane.inner.lock().unwrap();
        let target = &mut inner.targets[index];
        match found {
            Ok(address) => {
                if target.address != Some(address) {
                    log(&format!("target {host}:{port} -> {}", address.ip()));
                }
                target.address = Some(address);
            }
            Err(error) => log(&format!("target {host}: {error}")),
        }
    }
}

async fn keep_resolving(shared: Arc<Shared>) {
    let mut every = tokio::time::interval(Duration::from_secs(60));
    every.tick().await;
    loop {
        every.tick().await;
        resolve_targets(&shared).await;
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
    let mut joined = 0;
    if config.multicast {
        for lane in &shared.lanes {
            for u in lane.display.universe..=lane.last_universe {
                let group = Ipv4Addr::new(239, 255, (u >> 8) as u8, (u & 255) as u8);
                if udp.join_multicast_v4(group, Ipv4Addr::UNSPECIFIED).is_ok() {
                    joined += 1; // else no multicast route: unicast still works
                }
            }
        }
    }
    log(&format!(
        "E1.31 on UDP {}{}",
        config.listen_port,
        if config.multicast { format!(", multicast groups joined: {joined}") } else { String::new() },
    ));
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
    let mut destinations: Vec<SocketAddr> = Vec::new();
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
            let key = hex(&data.cid);
            let source = inner.sources.entry(key.clone()).or_insert_with(|| {
                let shown = if data.source.is_empty() { "no name" } else { data.source.as_str() };
                log(&format!(
                    "{}: stream from {} ({shown}, priority {}, CID {key})",
                    display.name,
                    remote.ip(),
                    data.priority
                ));
                Source {
                    cid: data.cid,
                    kept_out_forwarded: vec![None; (lane.last_universe - display.universe + 1) as usize],
                    address: remote.ip(),
                    name: String::new(),
                    priority: 0,
                    last_at: now,
                }
            });
            source.address = remote.ip();
            source.name.clone_from(&data.source);
            source.priority = data.priority;
            source.last_at = now;
            match inner.arbiter.decide(&data, now_ms) {
                Decision::Ignore => {
                    inner.stats.kept_out += 1;
                    continue;
                }
                Decision::KeptOut => {
                    inner.stats.kept_out += 1;
                    let last = &mut source.kept_out_forwarded[(data.universe - display.universe) as usize];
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
                            source_label(&data.source),
                            data.priority
                        ));
                    }
                }
            }
            destinations.extend(inner.targets.iter().filter_map(|t| t.address));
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
        for destination in &destinations {
            if out.send_to(outgoing, destination).await.is_ok() {
                lane.inner.lock().unwrap().stats.forwarded += 1;
            }
        }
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
        let active = shared.active(&inner);
        if active != was_active {
            was_active = active;
            log(&format!("{}: stream {}", lane.display.name, if active { "started" } else { "stopped" }));
            lane.active.send_replace(active);
        }
        if !inner.dirty {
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
) -> axum::response::Response {
    upgrade.on_upgrade(move |socket| card(socket, shared, 0, remote)).into_response()
}

/// /ws/<display>: that display's frames.
async fn display_websocket(
    upgrade: WebSocketUpgrade,
    UrlPath(name): UrlPath<String>,
    State(shared): State<Arc<Shared>>,
    ConnectInfo(remote): ConnectInfo<SocketAddr>,
) -> axum::response::Response {
    let Some(index) = shared.lane(Some(&name)).map(|lane| shared.lanes.iter().position(|l| std::ptr::eq(l, lane)).unwrap())
    else {
        return (axum::http::StatusCode::NOT_FOUND, format!("no display named {name}\n")).into_response();
    };
    upgrade.on_upgrade(move |socket| card(socket, shared, index, remote)).into_response()
}

/// One card: the latest frame only, so that a slow card gets fewer frames instead of a growing queue. A card that
/// shows the paint mode says so (`{"t":"watch","paint":true}`, false when it no longer does): it then gets the
/// drawing (paint.rs), after `{"t":"paint","live":true}`.
async fn card(mut socket: WebSocket, shared: Arc<Shared>, index: usize, remote: SocketAddr) {
    let lane = &shared.lanes[index];
    let connected = lane.cards.fetch_add(1, Ordering::SeqCst) + 1;
    log(&format!("{}: card connected from {} ({connected} connected)", lane.display.name, remote.ip()));
    let mut frames = lane.frames.subscribe();
    let mut active = lane.active.subscribe();
    let mut paint_frames = lane.paint_frames.subscribe();
    let mut paint_live = lane.paint_live.subscribe();
    let mut watching = false;
    let mut told_live = false; // the last paint state sent: the drawing only after live, as the card expects
    frames.mark_unchanged();
    let hello = lane.hello(*active.borrow_and_update());
    if socket.send(Message::Text(hello.into())).await.is_ok() {
        loop {
            tokio::select! {
                changed = frames.changed() => {
                    if changed.is_err() { break; }
                    let frame = frames.borrow_and_update().clone();
                    if socket.send(Message::Binary(frame)).await.is_err() { break; }
                }
                changed = active.changed() => {
                    if changed.is_err() { break; }
                    let hello = lane.hello(*active.borrow_and_update());
                    if socket.send(Message::Text(hello.into())).await.is_err() { break; }
                }
                changed = paint_live.changed(), if watching => {
                    if changed.is_err() { break; }
                    let live = *paint_live.borrow_and_update();
                    if live == told_live { continue; }
                    told_live = live;
                    if socket.send(Message::Text(paint_hello(live).into())).await.is_err() { break; }
                }
                changed = paint_frames.changed(), if watching => {
                    if changed.is_err() { break; }
                    let frame = paint_frames.borrow_and_update().clone();
                    if frame.is_empty() || !*lane.paint_live.borrow() { continue; }
                    if !told_live {
                        told_live = true;
                        if socket.send(Message::Text(paint_hello(true).into())).await.is_err() { break; }
                    }
                    if socket.send(Message::Binary(frame)).await.is_err() { break; }
                }
                message = socket.recv() => match message {
                    None | Some(Err(_)) | Some(Ok(Message::Close(_))) => break,
                    Some(Ok(Message::Text(text))) => {
                        let Some(wanted) = watch_request(&text) else { continue };
                        if wanted == watching { continue; }
                        watching = wanted;
                        lane.paint_watchers.send_modify(|count| if wanted { *count += 1 } else { *count -= 1 });
                        if wanted {
                            // What the relay already has, at once
                            let live = *paint_live.borrow_and_update();
                            let frame = paint_frames.borrow_and_update().clone();
                            told_live = live;
                            if socket.send(Message::Text(paint_hello(live).into())).await.is_err() { break; }
                            if live && !frame.is_empty() && socket.send(Message::Binary(frame)).await.is_err() { break; }
                        }
                    }
                    Some(Ok(_)) => {}
                },
            }
        }
    }
    if watching {
        lane.paint_watchers.send_modify(|count| *count -= 1);
    }
    let connected = lane.cards.fetch_sub(1, Ordering::SeqCst) - 1;
    log(&format!("{}: card left ({connected} connected)", lane.display.name));
}

/// `{"t":"watch","paint":<bool>}` from a card.
fn watch_request(text: &str) -> Option<bool> {
    let message: serde_json::Value = serde_json::from_str(text).ok()?;
    (message["t"] == "watch").then(|| message["paint"].as_bool()).flatten()
}

fn paint_hello(live: bool) -> String {
    json!({"t": "paint", "live": live}).to_string()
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
    (
        [(header::CONTENT_TYPE, "application/json"), (header::ACCESS_CONTROL_ALLOW_ORIGIN, "*")],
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
            "web": display.web_address().map(|(host, port)| format!("{host}:{port}"))}),
        "packets_per_second": inner.rate.pps,
        "frames_per_second": inner.rate.fps,
        "packets": inner.stats.packets,
        "forwarded": inner.stats.forwarded,
        "kept_out": inner.stats.kept_out,
        "sources": inner.sources.iter().map(|(cid, s)| json!({
            "cid": cid,
            "address": s.address.to_string(),
            "name": s.name,
            "priority": s.priority,
            "shown": inner.arbiter.shows(&s.cid, shared.now_ms()),
            "seconds_ago": s.last_at.elapsed().as_secs_f64().round() as u64,
        })).collect::<Vec<_>>(),
        "targets": inner.targets.iter().map(|t| json!({
            "target": format!("{}:{}", t.host, t.port),
            "address": t.address.map(|a| a.ip().to_string()),
        })).collect::<Vec<_>>(),
        "cards": lane.cards.load(Ordering::SeqCst),
    })
}
