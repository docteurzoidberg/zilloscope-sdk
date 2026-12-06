//! The paint mode's drawing for the cards (PLAN-WEB, study E2, solution F). The drawing is on the device only (its
//! web page draws there): no mirror can compute it. While at least one card of a display shows its paint mode (the
//! card is on screen and the device is in that mode: the card says so, `{"t":"watch","paint":true}`), the relay is a
//! client of the device's web channel (zilloscope_web, the WebSocket its page uses): it asks for the canvas, then
//! for it again after the strokes other clients draw (DRAWN), at most every 250 ms, and serves it to those cards as
//! raw RGB frames, after a `{"t":"paint","live":true}`. Once no card watches (2 s later), it leaves: the device has
//! few WebSocket places. When it cannot have the drawing, the watching cards are told why
//! (`{"t":"paint","live":false,"problem":…}`, and /status); a cause that lasts (the device and the relay of different
//! versions, no paint mode) is tried again less and less often, up to once a minute.
//!
//! The same connection serves the live effects (live.rs): while a card shows one (`{"t":"watch","live":true}`), the
//! relay is connected too, subscribed to the device's live feature (SUBSCRIBE 40, 1; 0 once no card watches), and
//! passes each SNAPSHOT 41 and SENSED 42 on to those cards, keeping the last snapshot and the values since. It asks
//! for the canvas only while a card shows the paint mode. A feature the device lacks ends the connection only when no
//! card watches the other.
//!
//! The channel (components/zilloscope_web/protocol.h, components/zilloscope_mode_paint/paint_feature.h): binary
//! messages, a header (version 2, type, request id: 1 to 255 from the client, echoed by the answer, 0 for the device's
//! own messages), then the payload. HELLO_REQUEST 2 -> HELLO 1 (the features); PING 3 -> PONG 4; CANVAS_REQUEST 18 ->
//! CANVAS 19 (width u16, height u16, RGB rows from the top); DRAWN 20; ERROR 5 (code, type answered). A device of
//! another version (its /zilloscope/info "protocol", or the first byte of its messages) is refused: retried later.

use std::net::SocketAddr;
use std::sync::Arc;
use std::time::Duration;

use axum::body::Bytes;
use futures_util::{SinkExt, StreamExt};
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::time::{Instant, MissedTickBehavior, timeout};
use tokio_tungstenite::tungstenite::Message;

use crate::live;
use crate::logging::log;
use crate::{Lane, Shared};

// The channel's numbers, generated from components/zilloscope_web/protocol.json (tools/gen_protocol.py).
use crate::protocol::{
    ERROR, FEATURES, HEADER, HELLO, HELLO_REQUEST, LIVE_SUBSCRIBE as SUBSCRIBE, PAINT_CANVAS as CANVAS,
    PAINT_CANVAS_REQUEST as CANVAS_REQUEST, PAINT_DRAWN as DRAWN, PING, PONG, VERSION,
};

/// Between two canvas requests, at least.
const ASK_EVERY: Duration = Duration::from_millis(250);
/// The device's places are few: kept this long after the last card stops watching (a dashboard redrawn).
const GRACE: Duration = Duration::from_secs(2);
const PING_EVERY: Duration = Duration::from_secs(5);
/// No answer for this long: the connection is dead.
const SILENT: Duration = Duration::from_secs(15);
const RETRY: Duration = Duration::from_secs(3);
/// A cause that lasts (versions, features) is tried again after RETRY, then twice as long each time, up to this.
const RETRY_MAX: Duration = Duration::from_secs(60);

/// Why the relay has no drawing: said to the cards. `lasting`: the device and the relay do not match (versions,
/// features), it will not change by itself.
#[derive(Debug)]
struct Failure {
    message: String,
    lasting: bool,
}

impl From<String> for Failure {
    fn from(message: String) -> Self {
        Self { message, lasting: false }
    }
}

impl From<&str> for Failure {
    fn from(message: &str) -> Self {
        message.to_string().into()
    }
}

fn lasting(message: String) -> Failure {
    Failure { message, lasting: true }
}

/// One display: a connection to the device while cards watch.
pub async fn run(shared: Arc<Shared>, index: usize) {
    let lane = &shared.lanes[index];
    let mut watchers = Watchers { paint: lane.paint_watchers.subscribe(), live: lane.live_watchers.subscribe() };
    let mut address: Option<SocketAddr> = None; // resolved once: a .local name takes seconds in the add-on
    let mut wait = RETRY;
    loop {
        while watchers.counts() == (0, 0) {
            if !watchers.changed().await {
                return;
            }
        }
        let result = session(lane, &mut watchers, &mut address).await;
        lane.paint_live.send_replace(false);
        lane.live_cache.lock().unwrap().clear();
        match result {
            Ok(()) => {
                lane.paint_problem.send_replace(String::new());
                wait = RETRY;
                log(&format!("{}: paint: left the device (no card watches)", lane.display.name));
            }
            Err(failure) => {
                address = None; // resolved again (the device may have another address)
                lane.paint_problem.send_replace(failure.message.clone());
                wait = if failure.lasting { (wait * 2).min(RETRY_MAX) } else { RETRY };
                log(&format!(
                    "{}: paint: {} (tried again in {} s)",
                    lane.display.name,
                    failure.message,
                    wait.as_secs()
                ));
                tokio::time::sleep(wait).await;
            }
        }
    }
}

/// The cards that show the paint mode, and those that show a live effect.
struct Watchers {
    paint: tokio::sync::watch::Receiver<usize>,
    live: tokio::sync::watch::Receiver<usize>,
}

impl Watchers {
    fn counts(&mut self) -> (usize, usize) {
        (*self.paint.borrow_and_update(), *self.live.borrow_and_update())
    }

    /// Waits for a change of either count: false once the relay stops.
    async fn changed(&mut self) -> bool {
        tokio::select! {
            changed = self.paint.changed() => changed.is_ok(),
            changed = self.live.changed() => changed.is_ok(),
        }
    }
}

async fn session(lane: &Lane, watchers: &mut Watchers, address: &mut Option<SocketAddr>) -> Result<(), Failure> {
    let (host, port) = lane.display.web_address().ok_or("no web address (the display's web option, or a target)")?;
    let web = match *address {
        Some(web) => web,
        None => {
            let found = timeout(Duration::from_secs(15), tokio::net::lookup_host((host.as_str(), port)))
                .await
                .map_err(|_| format!("{host}: not resolved in 15 s"))?
                .map_err(|error| format!("{host}: {error}"))?
                .find(SocketAddr::is_ipv4)
                .ok_or_else(|| format!("{host}: no IPv4 address"))?;
            *address = Some(found);
            found
        }
    };
    let ws_port = ws_port(web, &host).await?;
    let url = format!("ws://{}:{ws_port}/ws", web.ip());
    let (socket, _) = timeout(Duration::from_secs(5), tokio_tungstenite::connect_async(url.as_str()))
        .await
        .map_err(|_| format!("{url}: no answer"))?
        .map_err(|error| format!("{url}: {error}"))?;
    let (mut out, mut incoming) = socket.split();
    let mut requests = Requests::default();
    let send = |kind: u8, id: u8, payload: &[u8]| Message::Binary(frame(kind, id, payload).into());
    out.send(send(HELLO_REQUEST, requests.next(), &[])).await.map_err(|e| e.to_string())?;
    let (mut painting, mut following) = watchers.counts();
    let mut canvas_id = requests.next(); // the canvas request in flight
    if painting > 0 {
        out.send(send(CANVAS_REQUEST, canvas_id, &[])).await.map_err(|e| e.to_string())?;
    }
    log(&format!("{}: paint: connected to {url}", lane.display.name));

    let mut asking = painting > 0; // a canvas request in flight
    let mut stale = false; // strokes drawn since the last canvas asked
    // What the device's HELLO said it has (None before it): the paint mode, the live feature
    let mut paints: Option<bool> = None;
    let mut lives: Option<bool> = None;
    let mut subscribed = false;
    let mut asked = Instant::now();
    let mut heard = Instant::now();
    let mut alone_since: Option<Instant> = None;
    let mut ping = tokio::time::interval(PING_EVERY);
    ping.set_missed_tick_behavior(MissedTickBehavior::Skip);
    let mut tick = tokio::time::interval(ASK_EVERY);
    tick.set_missed_tick_behavior(MissedTickBehavior::Skip);
    let mut token: u32 = 0;
    loop {
        tokio::select! {
            changed = watchers.changed() => {
                if !changed { return Ok(()); }
                let was_painting = painting;
                (painting, following) = watchers.counts();
                alone_since = (painting == 0 && following == 0).then(Instant::now);
                if was_painting == 0 && painting > 0 { stale = true; } // the canvas asked by the tick
                let subscribe = following > 0 && lives == Some(true);
                if subscribe != subscribed {
                    subscribed = subscribe;
                    out.send(send(SUBSCRIBE, requests.next(), &[subscribe as u8])).await.map_err(|e| e.to_string())?;
                }
            }
            _ = tick.tick() => {
                if alone_since.is_some_and(|since| since.elapsed() >= GRACE) {
                    let _ = out.send(Message::Close(None)).await;
                    return Ok(());
                }
                if heard.elapsed() >= SILENT {
                    return Err(format!("{url}: silent for {} s", SILENT.as_secs()).into());
                }
                // A request lost (the device restarted its paint mode...): asked again after a second.
                if asking && asked.elapsed() >= Duration::from_secs(1) { stale = true; asking = false; }
                if stale && !asking && asked.elapsed() >= ASK_EVERY && painting > 0 && paints != Some(false) {
                    canvas_id = requests.next();
                    out.send(send(CANVAS_REQUEST, canvas_id, &[])).await.map_err(|e| e.to_string())?;
                    asking = true;
                    stale = false;
                    asked = Instant::now();
                }
            }
            _ = ping.tick() => {
                token = token.wrapping_add(1);
                out.send(send(PING, requests.next(), &token.to_le_bytes())).await.map_err(|e| e.to_string())?;
            }
            message = incoming.next() => {
                let data = match message {
                    None | Some(Ok(Message::Close(_))) => return Err(format!("{url}: closed by the device").into()),
                    Some(Err(error)) => return Err(format!("{url}: {error}").into()),
                    Some(Ok(Message::Binary(data))) => data,
                    Some(Ok(_)) => continue,
                };
                heard = Instant::now();
                if data.first().is_some_and(|&version| version != VERSION) {
                    return Err(lasting(format!("protocol version {} on the device, {VERSION} in the relay: update the \
                        device or the add-on", data[0])));
                }
                let Some((kind, id, payload)) = parse(&data) else { continue };
                match kind {
                    HELLO => {
                        let paint = feature_problem(payload, "paint", "the device's web page has no paint mode");
                        let live = feature_problem(payload, "live", "the device's web channel has no live feature \
                            (its firmware is older than the add-on): update the device");
                        // A feature missing ends the connection when no card watches the other
                        if let Some(problem) = &paint {
                            if following == 0 { return Err(lasting(problem.clone())); }
                            lane.paint_problem.send_replace(problem.clone());
                        }
                        if let Some(problem) = &live {
                            if painting == 0 { return Err(lasting(problem.clone())); }
                            log(&format!("{}: live: {problem}", lane.display.name));
                        }
                        paints = Some(paint.is_none());
                        lives = Some(live.is_none());
                        if following > 0 && live.is_none() {
                            subscribed = true;
                            out.send(send(SUBSCRIBE, requests.next(), &[1])).await.map_err(|e| e.to_string())?;
                            log(&format!("{}: live: subscribed", lane.display.name));
                        }
                    }
                    kind if live::is_live(kind) => {
                        let message = Bytes::from(data.to_vec());
                        lane.live_cache.lock().unwrap().add(&message);
                        let _ = lane.live_messages.send(message); // no card listening: dropped
                    }
                    CANVAS => {
                        asking = false;
                        let frame = canvas(payload, lane.display.width, lane.display.height)
                            .ok_or_else(|| format!("{url}: a canvas of another size than {} x {}",
                                lane.display.width, lane.display.height))?;
                        lane.paint_live.send_if_modified(|live| !std::mem::replace(live, true));
                        lane.paint_problem.send_if_modified(|problem| !std::mem::take(problem).is_empty());
                        lane.paint_frames.send_replace(frame);
                    }
                    DRAWN => stale = true,
                    ERROR if id == canvas_id && payload.get(1) == Some(&CANVAS_REQUEST) => {
                        // Refused: no paint mode yet (the device starting); asked again by the tick.
                        asking = false;
                        stale = true;
                    }
                    PONG | ERROR => {}
                    _ => {} // the other features' messages (home state...)
                }
            }
        }
    }
}

/// A message: the header, then the payload.
fn frame(kind: u8, id: u8, payload: &[u8]) -> Vec<u8> {
    let mut message = Vec::with_capacity(HEADER + payload.len());
    message.extend_from_slice(&[VERSION, kind, id]);
    message.extend_from_slice(payload);
    message
}

/// A message of this version: its type, request id and payload.
fn parse(data: &[u8]) -> Option<(u8, u8, &[u8])> {
    (data.len() >= HEADER && data[0] == VERSION).then(|| (data[1], data[2], &data[HEADER..]))
}

/// The request ids of a connection: 1 to 255, then 1 again (0 is the device's own messages).
#[derive(Default)]
struct Requests(u8);

impl Requests {
    fn next(&mut self) -> u8 {
        self.0 = if self.0 == u8::MAX { 1 } else { self.0 + 1 };
        self.0
    }
}

/// HELLO's payload: width u16, height u16, count u8, then each feature: name (length u8, bytes), first and last type.
/// The range of the wanted feature, if the device has it.
fn feature(payload: &[u8], wanted: &str) -> Option<(u8, u8)> {
    let count = *payload.get(4)?;
    let mut at = 5;
    for _ in 0..count {
        let length = *payload.get(at)? as usize;
        let name = payload.get(at + 1..at + 1 + length)?;
        let range = (*payload.get(at + 1 + length)?, *payload.get(at + 2 + length)?);
        if name == wanted.as_bytes() {
            return Some(range);
        }
        at += 1 + length + 2;
    }
    None
}

/// A feature's range as the relay numbers it (protocol.json).
fn range_of(name: &str) -> Option<(u8, u8)> {
    FEATURES.iter().find(|(feature, _, _)| *feature == name).map(|&(_, first, last)| (first, last))
}

/// Why the relay cannot use a feature of the device's HELLO (`missing` when it has not got it; other numbers), or
/// None when it can.
fn feature_problem(hello: &[u8], name: &str, missing: &str) -> Option<String> {
    let ours = range_of(name)?;
    match feature(hello, name) {
        None => Some(missing.to_string()),
        Some(range) if range != ours => Some(format!(
            "the device numbers the {name} messages {} to {}, the relay {} to {}: update the device or the add-on",
            range.0, range.1, ours.0, ours.1
        )),
        Some(_) => None,
    }
}

/// CANVAS's payload, if of the display's size: its RGB bytes.
fn canvas(payload: &[u8], width: u32, height: u32) -> Option<Bytes> {
    let w = u16::from_le_bytes([*payload.first()?, *payload.get(1)?]) as u32;
    let h = u16::from_le_bytes([*payload.get(2)?, *payload.get(3)?]) as u32;
    let pixels = payload.get(4..)?;
    (w == width && h == height && pixels.len() == (w * h * 3) as usize).then(|| Bytes::copy_from_slice(pixels))
}

/// The WebSocket port of the device's channel: its /zilloscope/info (a plain HTTP/1.0 request, no client library).
async fn ws_port(web: SocketAddr, host: &str) -> Result<u16, Failure> {
    let port = web.port();
    let fetch = async {
        let mut stream = tokio::net::TcpStream::connect(web).await.map_err(|e| e.to_string())?;
        let request = format!("GET /zilloscope/info HTTP/1.0\r\nHost: {host}\r\nConnection: close\r\n\r\n");
        stream.write_all(request.as_bytes()).await.map_err(|e| e.to_string())?;
        // Read up to the body's length: ESP-IDF's server keeps the connection open whatever the request asks.
        let mut answer = Answer::default();
        let mut buffer = [0u8; 1024];
        loop {
            let read = stream.read(&mut buffer).await.map_err(|e| e.to_string())?;
            if read == 0 || answer.push(&buffer[..read])? {
                break;
            }
        }
        Ok::<_, String>(answer.bytes)
    };
    let answer = timeout(Duration::from_secs(5), fetch).await.map_err(|_| "no answer".to_string()).and_then(|r| r);
    let answer = answer.map_err(|error| format!("http://{host}:{port}/zilloscope/info: {error}"))?;
    let text = String::from_utf8_lossy(&answer);
    let body = text.split_once("\r\n\r\n").map(|(_, body)| body).unwrap_or_default();
    info_ws_port(body).map_err(|failure| match failure.lasting {
        true => failure,
        false => format!("http://{host}:{port}/zilloscope/info: {}", failure.message).into(),
    })
}

/// The WebSocket port /zilloscope/info gives (its body, web_info_json), if the device speaks this protocol.
fn info_ws_port(body: &str) -> Result<u16, Failure> {
    let info: serde_json::Value = serde_json::from_str(body).map_err(|_| "not the zilloscope_web info".to_string())?;
    if let Some(protocol) = info["protocol"].as_u64().filter(|&p| p != VERSION as u64) {
        return Err(lasting(format!(
            "protocol version {protocol} on the device, {VERSION} in the relay: update the \
            device or the add-on"
        )));
    }
    Ok(info["ws_port"].as_u64().and_then(|p| u16::try_from(p).ok()).ok_or_else(|| "no ws_port".to_string())?)
}

/// The longest answer of /zilloscope/info read (it takes less than 1 KB): another server named by the `web` option (a
/// camera, a stream) is not read for 5 s.
const MAX_INFO: usize = 16 * 1024;

/// An HTTP answer as it comes: complete when it holds its headers and as many body bytes as its Content-Length says.
/// The end of the headers is looked for in what just came, not from the start each time.
#[derive(Default)]
struct Answer {
    bytes: Vec<u8>,
    body_at: Option<usize>,
    length: Option<usize>,
}

impl Answer {
    /// Whether the answer is complete with `data`; an error past MAX_INFO.
    fn push(&mut self, data: &[u8]) -> Result<bool, String> {
        let from = self.bytes.len().saturating_sub(3);
        self.bytes.extend_from_slice(data);
        if self.bytes.len() > MAX_INFO {
            return Err(format!("an answer over {} KB: not the zilloscope_web info", MAX_INFO / 1024));
        }
        if self.body_at.is_none()
            && let Some(end) = self.bytes[from..].windows(4).position(|w| w == b"\r\n\r\n")
        {
            let end = from + end;
            self.body_at = Some(end + 4);
            let headers = String::from_utf8_lossy(&self.bytes[..end]).to_ascii_lowercase();
            self.length = headers
                .lines()
                .find_map(|line| line.strip_prefix("content-length:"))
                .and_then(|v| v.trim().parse().ok());
        }
        Ok(matches!((self.body_at, self.length), (Some(at), Some(length)) if self.bytes.len() >= at + length))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A message of tests/web-channel/vectors.txt, shared with the display's and the page's tests.
    fn vector(name: &str) -> Vec<u8> {
        let text = include_str!("../../../tests/web-channel/vectors.txt");
        let line = text
            .lines()
            .find(|line| !line.starts_with('#') && line.split_whitespace().next() == Some(name))
            .unwrap_or_else(|| panic!("no {name} in tests/web-channel/vectors.txt"));
        let hex: String = line.split_whitespace().skip(1).collect();
        (0..hex.len()).step_by(2).map(|i| u8::from_str_radix(&hex[i..i + 2], 16).unwrap()).collect()
    }

    #[test]
    fn shared_messages() {
        // What the relay writes
        assert_eq!(frame(HELLO_REQUEST, 0, &[]), vector("hello_request"));
        assert_eq!(frame(PING, 0, &0x0403_0201u32.to_le_bytes()), vector("ping"));
        assert_eq!(frame(CANVAS_REQUEST, 7, &[]), vector("canvas_request"));
        // What it reads
        let hello = vector("hello");
        let (kind, id, payload) = parse(&hello).unwrap();
        assert_eq!((kind, id), (HELLO, 0));
        assert_eq!(feature(payload, "paint"), range_of("paint"));
        assert_eq!(feature(payload, "home"), Some((24, 29)));
        let error = vector("error_version");
        assert_eq!(parse(&error), Some((ERROR, 0, &[2u8, PING][..])), "ERROR VERSION of a PING");
        let message = vector("canvas");
        let (kind, id, payload) = parse(&message).unwrap();
        assert_eq!((kind, id), (CANVAS, 7));
        assert_eq!(canvas(payload, 2, 1).as_deref(), Some(&[0u8; 6][..]));
        assert_eq!(canvas(payload, 2, 2), None, "another size");
        let drawn = vector("drawn");
        assert_eq!(parse(&drawn).map(|(kind, id, _)| (kind, id)), Some((DRAWN, 0)), "another client drew");
        // /zilloscope/info (tests/web-channel/payloads.txt)
        assert_eq!(info_ws_port(&payload_json("web_info")).ok(), Some(81));
    }

    /// A JSON payload of tests/web-channel/payloads.txt, as the display writes it.
    fn payload_json(name: &str) -> String {
        let text = include_str!("../../../tests/web-channel/payloads.txt");
        let line = text
            .lines()
            .find(|line| !line.starts_with('#') && line.split_whitespace().next() == Some(name))
            .unwrap_or_else(|| panic!("no {name} in tests/web-channel/payloads.txt"));
        line[name.len()..].trim().to_string()
    }

    /// A device of another version, seen by its /zilloscope/info: a cause that lasts, told in words for the cards.
    #[tokio::test]
    async fn info_of_another_version_lasts() {
        let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
        let address = listener.local_addr().unwrap();
        tokio::spawn(async move {
            let (mut stream, _) = listener.accept().await.unwrap();
            let mut request = [0u8; 512];
            let _ = stream.read(&mut request).await;
            let body = r#"{"protocol":1,"ws_port":81}"#;
            let answer = format!("HTTP/1.1 200 OK\r\nContent-Length: {}\r\n\r\n{body}", body.len());
            stream.write_all(answer.as_bytes()).await.unwrap();
        });
        let failure = ws_port(address, "127.0.0.1").await.unwrap_err();
        assert!(failure.lasting);
        assert_eq!(
            failure.message,
            "protocol version 1 on the device, 2 in the relay: update the device or the add-on"
        );
        let failure: Failure = format!("{address}: no answer").into();
        assert!(!failure.lasting, "a network failure may pass");
    }

    #[test]
    fn header_of_version_2() {
        assert_eq!(frame(PING, 7, &[1, 0, 0, 0]), [2, PING, 7, 1, 0, 0, 0]);
        assert_eq!(parse(&[2, CANVAS, 9, 35, 0]), Some((CANVAS, 9, &[35u8, 0][..])));
        assert_eq!(parse(&[2, DRAWN, 0]), Some((DRAWN, 0, &[][..])), "the device's own message, no payload");
        assert_eq!(parse(&[2, CANVAS]), None, "shorter than the header");
        assert_eq!(parse(&[1, ERROR, 2, CANVAS_REQUEST]), None, "version 1");
    }

    #[test]
    fn request_ids_skip_zero() {
        let mut requests = Requests::default();
        assert_eq!(requests.next(), 1);
        for _ in 2..=255 {
            requests.next();
        }
        assert_eq!(requests.next(), 1, "after 255");
    }

    #[test]
    fn hello_features() {
        // 35 x 25, two features: home 24..29, paint 16..20
        let hello = [35, 0, 25, 0, 2, 4, b'h', b'o', b'm', b'e', 24, 29, 5, b'p', b'a', b'i', b'n', b't', 16, 20];
        assert_eq!(feature(&hello, "paint"), Some((16, 20)));
        assert_eq!(feature(&hello, "paint"), range_of("paint"));
        assert_eq!(feature(&hello, "home"), Some((24, 29)));
        assert_eq!(feature(&hello, "draw"), None);
        assert_eq!(feature(&hello[..8], "paint"), None, "truncated");
    }

    /// Whether an answer given in these pieces is complete.
    fn complete(pieces: &[&[u8]]) -> Result<bool, String> {
        let mut answer = Answer::default();
        let mut done = false;
        for piece in pieces {
            done = answer.push(piece)?;
        }
        Ok(done)
    }

    #[test]
    fn answer_complete_by_its_length() {
        assert_eq!(complete(&[b"HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\n{}"]), Ok(false));
        assert_eq!(complete(&[b"HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\n{}{}"]), Ok(true));
        assert_eq!(complete(&[b"HTTP/1.1 200 OK\r\nContent-Len"]), Ok(false));
        assert_eq!(complete(&[b"HTTP/1.0 200 OK\r\n\r\n{}"]), Ok(false), "no length: read to the end");
        // The end of the headers cut between two pieces
        assert_eq!(complete(&[b"HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r", b"\n{}"]), Ok(true));
        assert_eq!(complete(&[b"HTTP/1.1 200 OK\r\nContent-Length: 2\r\n", b"\r\n{", b"}"]), Ok(true));
        let endless = vec![b'x'; 1024];
        let pieces: Vec<&[u8]> = (0..17).map(|_| &endless[..]).collect();
        assert!(complete(&pieces).unwrap_err().contains("over 16 KB"), "another server: given up");
    }

    /// A server that never stops talking (a camera's stream): given up after 16 KB, not after 5 s of reading.
    #[tokio::test]
    async fn a_talkative_server_is_given_up() {
        let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
        let address = listener.local_addr().unwrap();
        tokio::spawn(async move {
            let (mut stream, _) = listener.accept().await.unwrap();
            let mut request = [0u8; 512];
            let _ = stream.read(&mut request).await;
            let _ = stream.write_all(b"HTTP/1.1 200 OK\r\nContent-Type: video/mjpeg\r\n\r\n").await;
            while stream.write_all(&[0u8; 4096]).await.is_ok() {}
        });
        let started = std::time::Instant::now();
        let failure = ws_port(address, "127.0.0.1").await.unwrap_err();
        assert!(failure.message.contains("over 16 KB"), "{}", failure.message);
        assert!(started.elapsed() < Duration::from_secs(2));
    }

    #[test]
    fn canvas_of_the_display_size_only() {
        let mut payload = vec![2, 0, 1, 0];
        payload.extend_from_slice(&[1, 2, 3, 4, 5, 6]);
        assert_eq!(canvas(&payload, 2, 1).as_deref(), Some(&[1u8, 2, 3, 4, 5, 6][..]));
        assert_eq!(canvas(&payload, 3, 1), None);
        assert_eq!(canvas(&payload[..8], 2, 1), None);
    }

    /* ---- a session against a fake device: its /zilloscope/info, then its channel */

    use std::sync::atomic::{AtomicUsize, Ordering};

    use axum::Router;
    use axum::extract::ws::{Message as DeviceMessage, WebSocketUpgrade};
    use axum::routing::get;

    use crate::protocol::{LIVE_SENSED, LIVE_SNAPSHOT};

    /// What the fake device answers: the protocol of its info, the size of its canvas, whether it has the live
    /// feature (then, subscribed, a snapshot in two parts, a value every 20 ms, a snapshot again every 30 values).
    #[derive(Clone, Copy)]
    struct Device {
        protocol: u8,
        width: u16,
        height: u16,
        live: bool,
    }

    /// The canvas requests the device received, whether the relay left, its subscriptions to the live feature.
    #[derive(Default)]
    struct Seen {
        canvases: AtomicUsize,
        closed: AtomicUsize,
        subscribed: AtomicUsize,
        unsubscribed: AtomicUsize,
    }

    /// A snapshot's two parts (its number, then a byte of data each), and a step's values (one step, mask 0).
    fn snapshot(number: u8) -> [Vec<u8>; 2] {
        [0, 1].map(|index| frame(LIVE_SNAPSHOT, 0, &[number, 0, index, 2, 0xa0 + index]))
    }

    fn sensed(step: u32) -> Vec<u8> {
        let mut payload = vec![1];
        payload.extend(step.to_le_bytes());
        payload.push(0);
        frame(LIVE_SENSED, 0, &payload)
    }

    async fn fake_device(device: Device, seen: Arc<Seen>) -> SocketAddr {
        let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
        let address = listener.local_addr().unwrap();
        let port = address.port();
        let info = move || async move { axum::Json(serde_json::json!({"protocol": device.protocol, "ws_port": port})) };
        let channel = move |upgrade: WebSocketUpgrade| async move {
            upgrade.on_upgrade(move |mut socket| async move {
                let mut drawn_sent = false;
                let (mut subscribed, mut step, mut number) = (false, 0u32, 0u8);
                let mut values = tokio::time::interval(Duration::from_millis(20));
                loop {
                    let message = tokio::select! {
                        message = socket.recv() => message,
                        _ = values.tick(), if subscribed => {
                            step += 1;
                            let mut out = Vec::new();
                            if step % 30 == 0 {
                                number += 1;
                                out.extend(snapshot(number));
                            }
                            out.push(sensed(step));
                            for message in out {
                                if socket.send(DeviceMessage::Binary(message.into())).await.is_err() { return; }
                            }
                            continue;
                        }
                    };
                    let Some(Ok(message)) = message else { break };
                    let DeviceMessage::Binary(data) = message else {
                        seen.closed.fetch_add(1, Ordering::SeqCst);
                        break;
                    };
                    let Some((kind, id, payload)) = parse(&data) else { continue };
                    let answer = match kind {
                        HELLO_REQUEST => {
                            let (first, last) = range_of("paint").unwrap();
                            let mut payload = [device.width.to_le_bytes(), device.height.to_le_bytes()].concat();
                            payload.extend([1 + device.live as u8, 5]);
                            payload.extend(b"paint");
                            payload.extend([first, last]);
                            if device.live {
                                let (first, last) = range_of("live").unwrap();
                                payload.push(4);
                                payload.extend(b"live");
                                payload.extend([first, last]);
                            }
                            frame(HELLO, id, &payload)
                        }
                        SUBSCRIBE if payload == [1] => {
                            seen.subscribed.fetch_add(1, Ordering::SeqCst);
                            subscribed = true;
                            for part in snapshot(number) {
                                if socket.send(DeviceMessage::Binary(part.into())).await.is_err() {
                                    return;
                                }
                            }
                            continue;
                        }
                        SUBSCRIBE => {
                            seen.unsubscribed.fetch_add(1, Ordering::SeqCst);
                            subscribed = false;
                            continue;
                        }
                        CANVAS_REQUEST => {
                            let n = seen.canvases.fetch_add(1, Ordering::SeqCst) as u8 + 1;
                            let mut payload = [device.width.to_le_bytes(), device.height.to_le_bytes()].concat();
                            payload.extend(vec![n; device.width as usize * device.height as usize * 3]);
                            frame(CANVAS, id, &payload)
                        }
                        _ => continue,
                    };
                    if socket.send(DeviceMessage::Binary(answer.into())).await.is_err() {
                        break;
                    }
                    // Strokes drawn by another client, once: the relay asks for the canvas again
                    if kind == CANVAS_REQUEST && !drawn_sent {
                        drawn_sent = true;
                        let _ = socket.send(DeviceMessage::Binary(frame(DRAWN, 0, &[]).into())).await;
                    }
                }
            })
        };
        let app = Router::new().route("/zilloscope/info", get(info)).route("/ws", get(channel));
        tokio::spawn(async move { axum::serve(listener, app).await.unwrap() });
        address
    }

    /// The relay of one 35 x 25 display whose web page is `web`, with one card watching its paint mode.
    fn watched(web: SocketAddr) -> Arc<Shared> {
        let shared = relay_of(web);
        shared.lanes[0].paint_watchers.send_replace(1);
        shared
    }

    /// The relay of one 35 x 25 display, "Mini", whose web page is `web`; no card yet.
    fn relay_of(web: SocketAddr) -> Arc<Shared> {
        let file = std::env::temp_dir().join(format!("zilloscope-paint-test-{}-{}", std::process::id(), web.port()));
        let entry = format!(
            r#"{{"displays": [{{"name": "Mini", "width": 35, "height": 25, "universe": 1, "web": "{web}"}}]}}"#
        );
        std::fs::write(&file, entry).unwrap();
        Arc::new(Shared::new(crate::config::Config::load(&file, |_| None).unwrap()))
    }

    async fn until(what: &str, mut done: impl FnMut() -> bool) {
        let deadline = Instant::now() + Duration::from_secs(10);
        while !done() {
            assert!(Instant::now() < deadline, "{what}: not within 10 s");
            tokio::time::sleep(Duration::from_millis(20)).await;
        }
    }

    #[tokio::test]
    async fn the_drawing_served_asked_again_then_left() {
        let seen = Arc::new(Seen::default());
        let device = fake_device(Device { protocol: VERSION, width: 35, height: 25, live: false }, seen.clone()).await;
        let shared = watched(device);
        tokio::spawn(run(shared.clone(), 0));
        let lane = &shared.lanes[0];
        until("live", || *lane.paint_live.borrow()).await;
        assert_eq!(lane.paint_frames.borrow().len(), 35 * 25 * 3);
        // DRAWN: the canvas asked again, within ASK_EVERY, and served
        until("the second canvas", || lane.paint_frames.borrow().first() == Some(&2)).await;
        assert_eq!(seen.canvases.load(Ordering::SeqCst), 2);
        assert!(lane.paint_problem.borrow().is_empty());
        // No card watches any more: the relay leaves after GRACE, and gives the device its place back
        lane.paint_watchers.send_replace(0);
        until("left", || seen.closed.load(Ordering::SeqCst) == 1).await;
        assert!(!*lane.paint_live.borrow());
    }

    #[tokio::test]
    async fn another_size_or_another_version_said_to_the_cards() {
        let device =
            fake_device(Device { protocol: VERSION, width: 34, height: 25, live: false }, Arc::default()).await;
        let shared = watched(device);
        tokio::spawn(run(shared.clone(), 0));
        until("a problem", || !shared.lanes[0].paint_problem.borrow().is_empty()).await;
        assert!(shared.lanes[0].paint_problem.borrow().contains("a canvas of another size than 35 x 25"));
        let device =
            fake_device(Device { protocol: VERSION + 1, width: 35, height: 25, live: false }, Arc::default()).await;
        let shared = watched(device);
        tokio::spawn(run(shared.clone(), 0));
        until("a problem", || !shared.lanes[0].paint_problem.borrow().is_empty()).await;
        let problem = shared.lanes[0].paint_problem.borrow().clone();
        assert!(problem.starts_with(&format!("protocol version {} on the device", VERSION + 1)), "{problem}");
        assert!(!*shared.lanes[0].paint_live.borrow());
    }

    /// Only a live effect watched: subscribed, the messages kept and passed on, no canvas asked; unsubscribed, then
    /// left GRACE after the last card.
    #[tokio::test]
    async fn a_live_effect_followed_then_left() {
        let seen = Arc::new(Seen::default());
        let device = fake_device(Device { protocol: VERSION, width: 35, height: 25, live: true }, seen.clone()).await;
        let shared = relay_of(device);
        let lane = &shared.lanes[0];
        let mut messages = lane.live_messages.subscribe();
        lane.live_watchers.send_replace(1);
        tokio::spawn(run(shared.clone(), 0));
        until("kept", || lane.live_cache.lock().unwrap().len() >= 6).await;
        assert_eq!(seen.subscribed.load(Ordering::SeqCst), 1);
        assert_eq!(seen.canvases.load(Ordering::SeqCst), 0, "no card shows the paint mode: no canvas asked");
        let first = messages.recv().await.unwrap();
        assert_eq!(first[1], LIVE_SNAPSHOT, "passed on as they come");
        let left = Instant::now();
        lane.live_watchers.send_replace(0);
        until("unsubscribed", || seen.unsubscribed.load(Ordering::SeqCst) == 1).await;
        until("left", || seen.closed.load(Ordering::SeqCst) == 1).await;
        assert!(left.elapsed() >= GRACE - Duration::from_millis(300), "left {:?} after the last card", left.elapsed());
        until("forgotten", || lane.live_cache.lock().unwrap().len() == 0).await;
    }

    /// A card arriving while the relay follows: the last snapshot, then every step's values, without a gap.
    #[tokio::test]
    async fn a_card_arriving_gets_the_snapshot_then_every_value() {
        let seen = Arc::new(Seen::default());
        let device = fake_device(Device { protocol: VERSION, width: 35, height: 25, live: true }, seen.clone()).await;
        let shared = relay_of(device);
        let lane = &shared.lanes[0];
        lane.live_watchers.send_replace(1); // a first card
        tokio::spawn(run(shared.clone(), 0));
        until("a second snapshot", || {
            seen.subscribed.load(Ordering::SeqCst) == 1 && {
                let kept = lane.live_cache.lock().unwrap().messages();
                kept.first().is_some_and(|part| part[HEADER] >= 1) && kept.len() >= 5
            }
        })
        .await;
        let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
        let relay = listener.local_addr().unwrap();
        tokio::spawn(crate::http::serve(listener, crate::app(shared.clone()), Default::default(), Default::default()));
        let (mut card, _) = tokio_tungstenite::connect_async(format!("ws://{relay}/ws/mini")).await.unwrap();
        card.send(Message::Text(r#"{"t":"frames","tagged":true}"#.into())).await.unwrap();
        card.send(Message::Text(r#"{"t":"watch","live":true}"#.into())).await.unwrap();
        let (mut parts, mut steps) = (Vec::new(), Vec::new());
        while steps.len() < 60 {
            let message = timeout(Duration::from_secs(5), card.next()).await.expect("a message").unwrap().unwrap();
            let Message::Binary(data) = message else { continue };
            assert_eq!((data[0], data[1]), (2, VERSION), "a live message, tagged 2");
            match data[2] {
                LIVE_SNAPSHOT if steps.is_empty() => parts.push(data[HEADER + 3]),
                LIVE_SNAPSHOT => {}
                _ => steps.push(u32::from_le_bytes(data[HEADER + 2..HEADER + 6].try_into().unwrap())),
            }
        }
        assert_eq!(parts[..2], [0, 1], "the snapshot's two parts first");
        assert!(steps[0] % 30 == 0 || steps[0] % 30 == 1, "the values from the snapshot's step: {}", steps[0]);
        for pair in steps.windows(2) {
            assert!(pair[1] <= pair[0] + 1, "a gap: {} then {}", pair[0], pair[1]);
        }
        assert!(steps.last().unwrap() - steps[0] >= 50);
        until("two cards", || *lane.live_watchers.borrow() == 2).await;
        card.send(Message::Close(None)).await.unwrap();
        until("one card", || *lane.live_watchers.borrow() == 1).await;
        assert_eq!(seen.unsubscribed.load(Ordering::SeqCst), 0, "a card still watches");
    }
}
