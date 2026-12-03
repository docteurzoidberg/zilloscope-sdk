//! UPnP events (GENA, UDA 1.1 section 4): subscriptions per service, and the NOTIFY requests that tell subscribers what
//! changed. AVTransport and RenderingControl send their changes in LastChange (DLNA), ConnectionManager its variables
//! themselves. Each subscription has its own task: its notifications go out in order, and a subscriber that does not
//! answer delays no other. A notification that fails is dropped (the next event carries the state anyway, and Home
//! Assistant polls too).
//!
//! Bounds, against a client of the network that would make the renderer send requests for it (CallStranger,
//! CVE-2020-12695) or pile them up: a callback goes back to the address the SUBSCRIBE came from only, 4 of them at
//! most; 16 subscriptions per service (a new one ends the oldest); a queue of 16 notifications per subscription, the
//! newer dropped when it is full (the subscriber sees the gap in SEQ).

use std::collections::HashMap;
use std::net::IpAddr;
use std::sync::Mutex;
use std::time::Duration;

use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::net::TcpStream;
use tokio::sync::mpsc;
use tokio::time::Instant;

use crate::cid;
use crate::description::Service;
use crate::logging::log;
use crate::xml::escape;

/// Subscriptions last at most this long without a renewal.
pub const MAX_TIMEOUT: Duration = Duration::from_secs(1800);
const MIN_TIMEOUT: Duration = Duration::from_secs(60);
const SEND_TIMEOUT: Duration = Duration::from_secs(3);
pub const MAX_CALLBACKS: usize = 4;
pub const MAX_SUBSCRIPTIONS: usize = 16;
const QUEUE: usize = 16;

struct Subscription {
    service: Service,
    expires: Instant,
    /// Its rank among the subscriptions made: the oldest ends first when there are too many.
    made: u64,
    seq: u32,
    /// To its task, which ends when the subscription goes.
    queue: mpsc::Sender<(u32, String)>,
}

impl Subscription {
    fn notify(&mut self, body: String) {
        let _ = self.queue.try_send((self.seq, body));
        // Wraps to 1: 0 is the initial event only.
        self.seq = self.seq.checked_add(1).unwrap_or(1);
    }
}

#[derive(Default)]
pub struct Subscriptions {
    all: Mutex<HashMap<String, Subscription>>,
    made: Mutex<u64>,
}

/// The requested subscription length ("Second-1800", "infinite"), within bounds.
pub fn timeout(header: Option<&str>) -> Duration {
    let seconds = header.and_then(|h| h.trim().strip_prefix("Second-")).and_then(|s| s.parse::<u64>().ok());
    seconds.map_or(MAX_TIMEOUT, |s| Duration::from_secs(s).clamp(MIN_TIMEOUT, MAX_TIMEOUT))
}

/// The URLs of a CALLBACK header ("<http://a/b><http://c/d>") that go back to `from`, the address the SUBSCRIBE came
/// from (by its IP address, as Home Assistant gives it), MAX_CALLBACKS at most.
pub fn callbacks(header: &str, from: IpAddr) -> Vec<String> {
    header
        .split('<')
        .filter_map(|part| part.split_once('>').map(|(url, _)| url.trim().to_string()))
        .filter(|url| callback_host(url) == Some(from.to_canonical()))
        .take(MAX_CALLBACKS)
        .collect()
}

/// The IP address an http:// URL names, or None (another scheme, a host name).
fn callback_host(url: &str) -> Option<IpAddr> {
    let authority = url.strip_prefix("http://")?.split('/').next()?;
    let host = match authority.strip_prefix('[') {
        Some(rest) => rest.split(']').next()?,
        None => authority.rsplit_once(':').map_or(authority, |(host, _)| host),
    };
    host.parse::<IpAddr>().ok().map(|ip| ip.to_canonical())
}

impl Subscriptions {
    /// A new subscription: its SID. `initial`: the first event (all the evented variables), sent at once.
    pub fn subscribe(&self, service: Service, callbacks: Vec<String>, timeout: Duration, initial: String) -> String {
        let sid = format!("uuid:{}", cid::format(&cid::random()));
        let (queue, receiver) = mpsc::channel(QUEUE);
        tokio::spawn(send_all(sid.clone(), callbacks, receiver));
        let made = {
            let mut made = self.made.lock().unwrap();
            *made += 1;
            *made
        };
        let mut subscription = Subscription { service, expires: Instant::now() + timeout, made, seq: 0, queue };
        subscription.notify(initial);
        let mut all = self.all.lock().unwrap();
        let now = Instant::now();
        all.retain(|_, s| s.expires > now);
        while all.values().filter(|s| s.service == service).count() >= MAX_SUBSCRIPTIONS {
            let oldest = all.iter().filter(|(_, s)| s.service == service).min_by_key(|(_, s)| s.made);
            let oldest = oldest.map(|(sid, _)| sid.clone()).expect("a subscription of the service");
            all.remove(&oldest);
        }
        all.insert(sid.clone(), subscription);
        sid
    }

    /// Renews `sid` for `service`: false if unknown (expired, or never made).
    pub fn renew(&self, service: Service, sid: &str, timeout: Duration) -> bool {
        let mut all = self.all.lock().unwrap();
        match all.get_mut(sid) {
            Some(s) if s.service == service && s.expires > Instant::now() => {
                s.expires = Instant::now() + timeout;
                true
            }
            _ => false,
        }
    }

    pub fn unsubscribe(&self, service: Service, sid: &str) -> bool {
        let mut all = self.all.lock().unwrap();
        match all.get(sid) {
            Some(s) if s.service == service => all.remove(sid).is_some(),
            _ => false,
        }
    }

    /// Sends `body` to every subscriber of `service`.
    pub fn publish(&self, service: Service, body: &str) {
        let mut all = self.all.lock().unwrap();
        let now = Instant::now();
        all.retain(|_, s| s.expires > now);
        for subscription in all.values_mut().filter(|s| s.service == service) {
            subscription.notify(body.to_string());
        }
    }

    #[cfg(test)]
    pub fn count(&self) -> usize {
        self.all.lock().unwrap().len()
    }

    #[cfg(test)]
    fn known(&self, sid: &str) -> bool {
        self.all.lock().unwrap().contains_key(sid)
    }
}

/// The notifications of one subscription, in order, each to the first callback that takes it.
async fn send_all(sid: String, callbacks: Vec<String>, mut queue: mpsc::Receiver<(u32, String)>) {
    let mut failing: Option<String> = None;
    while let Some((seq, body)) = queue.recv().await {
        let mut sent = false;
        for url in &callbacks {
            match tokio::time::timeout(SEND_TIMEOUT, send(url, &sid, seq, &body)).await {
                Ok(Ok(())) => {
                    sent = true;
                    break;
                }
                Ok(Err(error)) => report(&mut failing, url, &error),
                Err(_) => report(&mut failing, url, "no answer"),
            }
        }
        if sent {
            failing = None;
        }
    }
}

/// Logs a failure once, until a notification goes through again.
fn report(failing: &mut Option<String>, url: &str, error: &str) {
    if failing.as_deref() != Some(url) {
        log(&format!("event to {url}: {error}"));
        *failing = Some(url.to_string());
    }
}

/// One NOTIFY request; Ok when answered 2xx.
async fn send(url: &str, sid: &str, seq: u32, body: &str) -> Result<(), String> {
    let rest = url.strip_prefix("http://").ok_or("not an http URL")?;
    let (host, path) = rest.split_once('/').map_or((rest, "/".to_string()), |(h, p)| (h, format!("/{p}")));
    let address = if host.contains(':') { host.to_string() } else { format!("{host}:80") };
    let mut stream = TcpStream::connect(&address).await.map_err(|e| e.to_string())?;
    let request = format!(
        "NOTIFY {path} HTTP/1.1\r\nHOST: {host}\r\nCONTENT-TYPE: text/xml; charset=\"utf-8\"\r\nNT: upnp:event\r\n\
         NTS: upnp:propchange\r\nSID: {sid}\r\nSEQ: {seq}\r\nCONTENT-LENGTH: {}\r\nCONNECTION: close\r\n\r\n{body}",
        body.len()
    );
    stream.write_all(request.as_bytes()).await.map_err(|e| e.to_string())?;
    let mut answer = [0u8; 64];
    let mut length = 0;
    while length < 12 {
        match stream.read(&mut answer[length..]).await.map_err(|e| e.to_string())? {
            0 => break,
            n => length += n,
        }
    }
    let line = String::from_utf8_lossy(&answer[..length]);
    match line.split(' ').nth(1) {
        Some(code) if code.starts_with('2') => Ok(()),
        Some(code) => Err(format!("answered {code}")),
        None => Err("no answer".into()),
    }
}

/// The body of a notification carrying `variables` themselves.
pub fn property_set(variables: &[(&str, String)]) -> String {
    let mut body = String::from(
        r#"<?xml version="1.0" encoding="utf-8"?><e:propertyset xmlns:e="urn:schemas-upnp-org:event-1-0">"#,
    );
    for (name, value) in variables {
        body.push_str(&format!("<e:property><{name}>{}</{name}></e:property>", escape(value)));
    }
    body.push_str("</e:propertyset>");
    body
}

/// The body of a notification carrying `variables` in LastChange; Volume and Mute are on channel Master.
pub fn last_change(service: Service, variables: &[(&str, String)]) -> String {
    let namespace = match service {
        Service::RenderingControl => "urn:schemas-upnp-org:metadata-1-0/RCS/",
        _ => "urn:schemas-upnp-org:metadata-1-0/AVT/",
    };
    let mut event = format!(r#"<Event xmlns="{namespace}"><InstanceID val="0">"#);
    for (name, value) in variables {
        let channel = if matches!(*name, "Volume" | "Mute") { r#" channel="Master""# } else { "" };
        event.push_str(&format!(r#"<{name}{channel} val="{}"/>"#, escape(value)));
    }
    event.push_str("</InstanceID></Event>");
    property_set(&[("LastChange", event)])
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::xml;
    use tokio::net::TcpListener;

    #[test]
    fn headers() {
        assert_eq!(timeout(Some("Second-300")), Duration::from_secs(300));
        assert_eq!(timeout(Some("Second-5")), MIN_TIMEOUT);
        assert_eq!(timeout(Some("infinite")), MAX_TIMEOUT);
        assert_eq!(timeout(None), MAX_TIMEOUT);
        let ha: IpAddr = "10.0.0.2".parse().unwrap();
        assert_eq!(callbacks("<http://10.0.0.2:8001/notify> <http://b/x>", ha), ["http://10.0.0.2:8001/notify"]);
        assert!(callbacks("http://no-brackets", ha).is_empty());
        // Elsewhere than the subscriber: another host, the renderer's own services, another scheme
        assert!(callbacks("<http://10.0.0.3:8001/n><http://127.0.0.1:8123/api><https://10.0.0.2/n>", ha).is_empty());
        assert!(callbacks("<http://10.0.0.2@127.0.0.1:80/n><http://10.0.0.2.evil.example/n>", ha).is_empty());
        let mapped: IpAddr = "::ffff:10.0.0.2".parse().unwrap();
        assert_eq!(callbacks("<http://10.0.0.2/n>", mapped), ["http://10.0.0.2/n"]);
        let v6: IpAddr = "fe80::1".parse().unwrap();
        assert_eq!(callbacks("<http://[fe80::1]:8001/n>", v6), ["http://[fe80::1]:8001/n"]);
        let many: String = (0..10).map(|i| format!("<http://10.0.0.2:{}/n>", 8000 + i)).collect();
        assert_eq!(callbacks(&many, ha).len(), MAX_CALLBACKS);
    }

    #[test]
    fn last_change_is_escaped_inside_the_property() {
        let body = last_change(
            Service::AvTransport,
            &[("TransportState", "PLAYING".into()), ("AVTransportURI", "http://a/b?x=1&y=2".into())],
        );
        let set = xml::parse(&body).unwrap();
        let inner = &set.child("property").unwrap().child("LastChange").unwrap().text;
        let event = xml::parse(inner).unwrap();
        let instance = event.child("InstanceID").unwrap();
        assert_eq!(instance.child("TransportState").unwrap().attribute("val"), Some("PLAYING"));
        assert_eq!(instance.child("AVTransportURI").unwrap().attribute("val"), Some("http://a/b?x=1&y=2"));
        let rc = last_change(Service::RenderingControl, &[("Volume", "30".into())]);
        assert!(rc.contains("RCS/") && rc.contains("channel=&quot;Master&quot;"));
    }

    /// The NOTIFY requests a callback server receives: (SID, SEQ, body).
    async fn listen() -> (String, mpsc::UnboundedReceiver<(String, String, String)>) {
        let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
        let url = format!("http://{}/notify", listener.local_addr().unwrap());
        let (tx, rx) = mpsc::unbounded_channel();
        tokio::spawn(async move {
            loop {
                let (mut stream, _) = listener.accept().await.unwrap();
                let mut request = Vec::new();
                let mut buffer = [0u8; 4096];
                loop {
                    let n = stream.read(&mut buffer).await.unwrap();
                    request.extend_from_slice(&buffer[..n]);
                    let text = String::from_utf8_lossy(&request).to_string();
                    if let Some((head, body)) = text.split_once("\r\n\r\n") {
                        let header = |name: &str| {
                            head.lines().find_map(|l| l.strip_prefix(name)).unwrap_or_default().trim().to_string()
                        };
                        let length: usize = header("CONTENT-LENGTH:").parse().unwrap();
                        if body.len() >= length {
                            assert!(head.starts_with("NOTIFY /notify HTTP/1.1") && header("NTS:") == "upnp:propchange");
                            tx.send((header("SID:"), header("SEQ:"), body.to_string())).unwrap();
                            stream.write_all(b"HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n").await.unwrap();
                            break;
                        }
                    }
                }
            }
        });
        (url, rx)
    }

    #[tokio::test]
    async fn subscribe_publish_renew_unsubscribe() {
        let subscriptions = Subscriptions::default();
        let (url, mut received) = listen().await;
        let dead = TcpListener::bind("127.0.0.1:0").await.unwrap();
        let silent = format!("http://{}/notify", dead.local_addr().unwrap()); // accepts, never answers
        let other = subscriptions.subscribe(Service::AvTransport, vec![silent], MAX_TIMEOUT, "lost".into());
        let sid = subscriptions.subscribe(
            Service::AvTransport,
            vec!["http://127.0.0.1:1/dead".into(), url],
            MAX_TIMEOUT,
            "first".into(),
        );
        assert!(sid.starts_with("uuid:") && sid.len() == 41);
        assert_eq!(received.recv().await.unwrap(), (sid.clone(), "0".into(), "first".into()));
        subscriptions.publish(Service::AvTransport, "second");
        subscriptions.publish(Service::RenderingControl, "not for it");
        subscriptions.publish(Service::AvTransport, "third");
        assert_eq!(received.recv().await.unwrap().1, "1");
        assert_eq!(received.recv().await.unwrap(), (sid.clone(), "2".into(), "third".into()));
        assert!(subscriptions.renew(Service::AvTransport, &sid, MAX_TIMEOUT));
        assert!(!subscriptions.renew(Service::RenderingControl, &sid, MAX_TIMEOUT));
        assert!(!subscriptions.renew(Service::AvTransport, "uuid:none", MAX_TIMEOUT));
        assert!(subscriptions.unsubscribe(Service::AvTransport, &sid));
        assert!(subscriptions.unsubscribe(Service::AvTransport, &other));
        assert_eq!(subscriptions.count(), 0);
        subscriptions.publish(Service::AvTransport, "nobody");
        assert!(tokio::time::timeout(Duration::from_millis(100), received.recv()).await.is_err());
    }

    #[tokio::test]
    async fn too_many_subscriptions_end_the_oldest() {
        let subscriptions = Subscriptions::default();
        let subscribe = |service| subscriptions.subscribe(service, vec![], MAX_TIMEOUT, String::new());
        let first = subscribe(Service::AvTransport);
        let other = subscribe(Service::RenderingControl);
        let rest: Vec<String> = (1..MAX_SUBSCRIPTIONS).map(|_| subscribe(Service::AvTransport)).collect();
        assert!(subscriptions.known(&first));
        let newest = subscribe(Service::AvTransport);
        assert!(!subscriptions.known(&first), "the oldest of the service ends");
        assert!(subscriptions.known(&other), "another service's stays");
        assert!(subscriptions.known(&newest) && rest.iter().all(|sid| subscriptions.known(sid)));
        assert_eq!(subscriptions.count(), MAX_SUBSCRIPTIONS + 1);
        // A subscriber that never takes them: the queue stays bounded
        for _ in 0..1000 {
            subscriptions.publish(Service::AvTransport, "event");
        }
    }
}
