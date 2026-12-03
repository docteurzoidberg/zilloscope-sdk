//! The DLNA renderer's HTTP side: device and service descriptions, SOAP control, event
//! subscriptions (SUBSCRIBE and UNSUBSCRIBE), and the task that turns state changes into events.

use std::net::SocketAddr;
use std::sync::{Arc, Mutex};

use axum::Router;
use axum::body::Body;
use axum::extract::{ConnectInfo, DefaultBodyLimit, Path, State};
use axum::handler::Handler;
use axum::http::{HeaderMap, HeaderValue, Method, StatusCode, header};
use axum::response::{IntoResponse, Response};
use axum::routing::{get, post};
use tokio::sync::Notify;

use crate::description::{self, DESCRIPTION_PATH, Service};
use crate::engine::{self, Command};
use crate::gena::{self, Subscriptions};
use crate::logging::log;
use crate::renderer::{Renderer, UpnpError};
use crate::xml::{self, escape};

/// The add-on's version in it (build_addon.py)
static SERVER: std::sync::LazyLock<String> =
    std::sync::LazyLock::new(|| format!("Linux UPnP/1.0 zilloscope-cast/{}", zilloscope_common::VERSION));
const XML: &str = "text/xml; charset=\"utf-8\"";
/// The largest request body: a request of Home Assistant is a few KB (the media's metadata, mostly).
const MAX_BODY: usize = 64 * 1024;

pub struct Dmr {
    renderer: Mutex<Renderer>,
    engine: engine::Handle,
    subscriptions: Subscriptions,
    /// The renderer's own state changed (media, volume): events to send.
    changed: Notify,
    description: String,
}

impl Dmr {
    pub fn new(name: &str, udn: &str, engine: engine::Handle) -> Arc<Self> {
        Arc::new(Self {
            renderer: Mutex::new(Renderer::default()),
            engine,
            subscriptions: Subscriptions::default(),
            changed: Notify::new(),
            description: description::device(name, udn),
        })
    }

    /// The first event of a subscription: every evented variable.
    fn initial_event(&self, service: Service) -> String {
        let renderer = self.renderer.lock().unwrap();
        match service {
            Service::AvTransport => gena::last_change(service, &renderer.transport_variables(&self.engine.status())),
            Service::RenderingControl => gena::last_change(service, &renderer.rendering_variables()),
            Service::ConnectionManager => gena::property_set(&Renderer::connection_variables()),
        }
    }
}

pub fn router(dmr: Arc<Dmr>) -> Router {
    Router::new()
        .route(DESCRIPTION_PATH, get(device))
        .route("/{service}/scpd.xml", get(scpd))
        .route("/{service}/control", post(control))
        // SUBSCRIBE and UNSUBSCRIBE are not standard HTTP methods: a handler service takes every method.
        .route_service("/{service}/event", subscription.with_state(dmr.clone()))
        .layer(DefaultBodyLimit::max(MAX_BODY))
        .with_state(dmr)
}

fn xml_response(status: StatusCode, body: String) -> Response {
    let mut response = (status, body).into_response();
    let headers = response.headers_mut();
    headers.insert(header::CONTENT_TYPE, HeaderValue::from_static(XML));
    headers.insert(header::SERVER, HeaderValue::from_str(&SERVER).expect("ASCII"));
    response
}

async fn device(State(dmr): State<Arc<Dmr>>) -> Response {
    xml_response(StatusCode::OK, dmr.description.clone())
}

async fn scpd(Path(service): Path<String>) -> Response {
    match Service::from_name(&service) {
        Some(service) => xml_response(StatusCode::OK, description::scpd(service)),
        None => StatusCode::NOT_FOUND.into_response(),
    }
}

fn soap_envelope(body: &str) -> String {
    format!(
        r#"<?xml version="1.0" encoding="utf-8"?>
<s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" s:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><s:Body>{body}</s:Body></s:Envelope>"#
    )
}

fn soap_fault(error: &UpnpError) -> Response {
    let body = format!(
        r#"<s:Fault><faultcode>s:Client</faultcode><faultstring>UPnPError</faultstring><detail><UPnPError xmlns="urn:schemas-upnp-org:control-1-0"><errorCode>{}</errorCode><errorDescription>{}</errorDescription></UPnPError></detail></s:Fault>"#,
        error.code, error.description
    );
    let mut response = xml_response(StatusCode::INTERNAL_SERVER_ERROR, soap_envelope(&body));
    response.headers_mut().insert("EXT", HeaderValue::from_static(""));
    response
}

/// What is worth a line in the log: commands, not the regular polling.
fn describe(call: &xml::SoapCall, renderer: &Renderer) -> Option<String> {
    match call.action.as_str() {
        "SetAVTransportURI" => {
            let title = renderer.title().map(|t| format!(" ({t})")).unwrap_or_default();
            Some(format!("media {}{title}", call.arg("CurrentURI").unwrap_or_default()))
        }
        "Play" | "Pause" | "Stop" => Some(call.action.to_lowercase()),
        "Seek" => Some(format!("seek to {}", call.arg("Target").unwrap_or_default())),
        "SetVolume" => Some(format!("volume {} (no sound)", call.arg("DesiredVolume").unwrap_or_default())),
        _ => None,
    }
}

async fn control(State(dmr): State<Arc<Dmr>>, Path(service): Path<String>, body: String) -> Response {
    let Some(service) = Service::from_name(&service) else { return StatusCode::NOT_FOUND.into_response() };
    let Ok(call) = xml::parse_soap(&body) else {
        return soap_fault(&UpnpError { code: 401, description: "Invalid Action" });
    };
    let (reply, said) = {
        let mut renderer = dmr.renderer.lock().unwrap();
        let reply = renderer.action(service, &call, &dmr.engine.status(), dmr.engine.position());
        let said = reply.is_ok().then(|| describe(&call, &renderer)).flatten();
        (reply, said)
    };
    let reply = match reply {
        Ok(reply) => reply,
        Err(error) => {
            log(&format!("{} refused: {} {}", call.action, error.code, error.description));
            return soap_fault(&error);
        }
    };
    if let Some(said) = said {
        log(&said);
    }
    if let Some(command) = reply.command {
        dmr.engine.apply(command).await;
    }
    dmr.changed.notify_one();
    let arguments: String = reply.out.iter().map(|(name, value)| format!("<{name}>{}</{name}>", escape(value))).collect();
    let body = format!(
        r#"<u:{action}Response xmlns:u="{urn}">{arguments}</u:{action}Response>"#,
        action = call.action,
        urn = service.urn()
    );
    let mut response = xml_response(StatusCode::OK, soap_envelope(&body));
    response.headers_mut().insert("EXT", HeaderValue::from_static(""));
    response
}

fn header_text<'a>(headers: &'a HeaderMap, name: &str) -> Option<&'a str> {
    headers.get(name).and_then(|v| v.to_str().ok()).map(str::trim)
}

fn empty(status: StatusCode) -> Response {
    let mut response = Response::new(Body::empty());
    *response.status_mut() = status;
    response.headers_mut().insert(header::SERVER, HeaderValue::from_str(&SERVER).expect("ASCII"));
    response
}

/// SUBSCRIBE (new or renewal) and UNSUBSCRIBE (UDA 1.1, 4.1).
async fn subscription(
    State(dmr): State<Arc<Dmr>>,
    ConnectInfo(from): ConnectInfo<SocketAddr>,
    Path(service): Path<String>,
    method: Method,
    headers: HeaderMap,
) -> Response {
    let Some(service) = Service::from_name(&service) else { return empty(StatusCode::NOT_FOUND) };
    let sid = header_text(&headers, "SID");
    let callback = header_text(&headers, "CALLBACK");
    let nt = header_text(&headers, "NT");
    let timeout = gena::timeout(header_text(&headers, "TIMEOUT"));
    match method.as_str() {
        "SUBSCRIBE" => {
            let sid = match (sid, callback, nt) {
                (Some(_), Some(_), _) | (Some(_), _, Some(_)) => return empty(StatusCode::BAD_REQUEST),
                (Some(sid), None, None) => {
                    if !dmr.subscriptions.renew(service, sid, timeout) {
                        return empty(StatusCode::PRECONDITION_FAILED);
                    }
                    sid.to_string()
                }
                (None, Some(callback), Some("upnp:event")) => {
                    let urls = gena::callbacks(callback, from.ip());
                    if urls.is_empty() {
                        log(&format!("{} events refused: no callback to {} itself", service.name(), from.ip()));
                        return empty(StatusCode::PRECONDITION_FAILED);
                    }
                    log(&format!("{} events to {}", service.name(), urls.join(", ")));
                    let initial = dmr.initial_event(service);
                    dmr.subscriptions.subscribe(service, urls, timeout, initial)
                }
                _ => return empty(StatusCode::PRECONDITION_FAILED),
            };
            let mut response = empty(StatusCode::OK);
            let headers = response.headers_mut();
            headers.insert("SID", HeaderValue::from_str(&sid).expect("ASCII"));
            let seconds = format!("Second-{}", timeout.as_secs());
            headers.insert("TIMEOUT", HeaderValue::from_str(&seconds).expect("ASCII"));
            headers.insert(header::CONTENT_LENGTH, HeaderValue::from_static("0"));
            response
        }
        "UNSUBSCRIBE" => match sid {
            Some(sid) if dmr.subscriptions.unsubscribe(service, sid) => empty(StatusCode::OK),
            _ => empty(StatusCode::PRECONDITION_FAILED),
        },
        _ => empty(StatusCode::METHOD_NOT_ALLOWED),
    }
}

/// Sends the events: what changed in the engine (state, media) or in the renderer (media, volume), since the last
/// event. Positions are not evented (UPnP AVTransport 2.2.27): they are polled.
pub async fn events(dmr: Arc<Dmr>) {
    let mut status = dmr.engine.watch();
    let (mut transport, mut rendering) = {
        let renderer = dmr.renderer.lock().unwrap();
        (renderer.transport_variables(&dmr.engine.status()), renderer.rendering_variables())
    };
    loop {
        tokio::select! {
            changed = status.changed() => if changed.is_err() { return },
            _ = dmr.changed.notified() => {}
        }
        let (now_transport, now_rendering) = {
            let renderer = dmr.renderer.lock().unwrap();
            (renderer.transport_variables(&dmr.engine.status()), renderer.rendering_variables())
        };
        let changes: Vec<_> = now_transport.iter().filter(|v| !transport.contains(v)).cloned().collect();
        if !changes.is_empty() {
            dmr.subscriptions.publish(Service::AvTransport, &gena::last_change(Service::AvTransport, &changes));
        }
        let changes: Vec<_> = now_rendering.iter().filter(|v| !rendering.contains(v)).cloned().collect();
        if !changes.is_empty() {
            let body = gena::last_change(Service::RenderingControl, &changes);
            dmr.subscriptions.publish(Service::RenderingControl, &body);
        }
        (transport, rendering) = (now_transport, now_rendering);
    }
}

/// A stop from outside (the end of the service).
pub async fn stop(dmr: &Dmr) {
    dmr.engine.apply(Command::Stop).await;
}

/// The renderer's HTTP routes, served on a free port: descriptions, SOAP control and its faults, event subscriptions.
#[cfg(test)]
mod tests {
    use super::*;
    use crate::e131::Source;
    use crate::player::{Fit, Output};
    use crate::sender::Sender;
    use tokio::io::{AsyncReadExt, AsyncWriteExt};

    async fn renderer() -> SocketAddr {
        let sink = tokio::net::UdpSocket::bind(("127.0.0.1", 0)).await.unwrap();
        let source = Source { cid: [7; 16], name: "test".into(), priority: 150 };
        let sender = Sender::new(sink.local_addr().unwrap(), source, 1, 35 * 25, 30).await.unwrap();
        let (engine, _) = engine::start(sender, Output { width: 35, height: 25, fps: 30, fit: Fit::Contain });
        let dmr = Dmr::new("Mini", "uuid:test", engine);
        let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
        let address = listener.local_addr().unwrap();
        tokio::spawn(crate::http::serve(listener, router(dmr), Default::default()));
        address
    }

    /// One request (`head`: its first line and headers); the status and the whole answer.
    async fn request(address: SocketAddr, head: &str, body: &str) -> (u16, String) {
        let mut stream = tokio::net::TcpStream::connect(address).await.unwrap();
        let head = format!("{head}\r\nHost: 127.0.0.1\r\nContent-Length: {}\r\nConnection: close\r\n\r\n", body.len());
        stream.write_all(head.as_bytes()).await.unwrap();
        stream.write_all(body.as_bytes()).await.unwrap();
        let mut answer = Vec::new();
        let _ = tokio::time::timeout(std::time::Duration::from_secs(5), stream.read_to_end(&mut answer)).await;
        let answer = String::from_utf8_lossy(&answer).into_owned();
        (answer.get(9..12).and_then(|code| code.parse().ok()).unwrap_or(0), answer)
    }

    fn soap(action: &str) -> String {
        format!(
            r#"<?xml version="1.0"?><s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/"><s:Body><u:{action} xmlns:u="urn:schemas-upnp-org:service:AVTransport:1"><InstanceID>0</InstanceID></u:{action}></s:Body></s:Envelope>"#
        )
    }

    #[tokio::test]
    async fn descriptions_and_control() {
        let at = renderer().await;
        let (status, description) = request(at, "GET /description.xml HTTP/1.1", "").await;
        assert!(status == 200 && description.contains("<friendlyName>Mini</friendlyName>"), "{description}");
        assert_eq!(request(at, "GET /AVTransport/scpd.xml HTTP/1.1", "").await.0, 200);
        assert_eq!(request(at, "GET /Nothing/scpd.xml HTTP/1.1", "").await.0, 404);
        let control = "POST /AVTransport/control HTTP/1.1\r\nContent-Type: text/xml";
        let (status, info) = request(at, control, &soap("GetTransportInfo")).await;
        assert!(status == 200 && info.contains("<CurrentTransportState>"), "{info}");
        // Not a SOAP call, an unknown action: a UPnP fault (500), not a crash
        let (status, fault) = request(at, control, "<not soap").await;
        assert!(status == 500 && fault.contains("<errorCode>401</errorCode>"), "{fault}");
        let (status, fault) = request(at, control, &soap("Teleport")).await;
        assert!(status == 500 && fault.contains("<errorCode>401</errorCode>"), "{fault}");
        assert_eq!(request(at, "POST /Nothing/control HTTP/1.1", &soap("Play")).await.0, 404);
    }

    #[tokio::test]
    async fn subscriptions_in_their_combinations() {
        let at = renderer().await;
        let event = "/AVTransport/event HTTP/1.1";
        let callback = "CALLBACK: <http://127.0.0.1:9/events>";
        // A new subscription: a SID and the timeout asked
        let (status, answer) = request(at, &format!("SUBSCRIBE {event}\r\n{callback}\r\nNT: upnp:event\r\nTIMEOUT: Second-300"), "").await;
        assert!(status == 200 && answer.to_ascii_lowercase().contains("timeout: second-300"), "{answer}");
        let sid = answer.lines().find_map(|l| l.strip_prefix("sid: ").or_else(|| l.strip_prefix("SID: "))).unwrap().trim().to_string();
        // Renewed by its SID alone; a SID with a callback or NT is a bad request; an unknown SID fails
        assert_eq!(request(at, &format!("SUBSCRIBE {event}\r\nSID: {sid}"), "").await.0, 200);
        assert_eq!(request(at, &format!("SUBSCRIBE {event}\r\nSID: {sid}\r\n{callback}"), "").await.0, 400);
        assert_eq!(request(at, &format!("SUBSCRIBE {event}\r\nSID: {sid}\r\nNT: upnp:event"), "").await.0, 400);
        assert_eq!(request(at, &format!("SUBSCRIBE {event}\r\nSID: uuid:unknown"), "").await.0, 412);
        // A callback without NT, another NT, or a callback to another machine than the subscriber: refused
        assert_eq!(request(at, &format!("SUBSCRIBE {event}\r\n{callback}"), "").await.0, 412);
        assert_eq!(request(at, &format!("SUBSCRIBE {event}\r\n{callback}\r\nNT: other"), "").await.0, 412);
        let elsewhere = "CALLBACK: <http://203.0.113.9/events>\r\nNT: upnp:event";
        assert_eq!(request(at, &format!("SUBSCRIBE {event}\r\n{elsewhere}"), "").await.0, 412);
        // UNSUBSCRIBE once; again, or without a SID: fails
        assert_eq!(request(at, &format!("UNSUBSCRIBE {event}\r\nSID: {sid}"), "").await.0, 200);
        assert_eq!(request(at, &format!("UNSUBSCRIBE {event}\r\nSID: {sid}"), "").await.0, 412);
        assert_eq!(request(at, &format!("UNSUBSCRIBE {event}"), "").await.0, 412);
        assert_eq!(request(at, &format!("GET {event}"), "").await.0, 405);
        assert_eq!(request(at, "SUBSCRIBE /Nothing/event HTTP/1.1\r\nNT: upnp:event", "").await.0, 404);
    }
}
