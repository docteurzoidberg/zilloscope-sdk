//! SSDP discovery (UDA 1.1 section 1): the renderer announces itself on 239.255.255.250:1900 (NOTIFY ssdp:alive at
//! the start and every ANNOUNCE_EVERY, ssdp:byebye at the end) and answers M-SEARCH requests. The description URL
//! carries the address of the interface that reaches whoever asks, so it works on a machine with several networks
//! (Home Assistant OS has Docker bridges beside the LAN).

use std::collections::HashMap;
use std::net::{Ipv4Addr, SocketAddr, SocketAddrV4, UdpSocket as StdUdpSocket};
use std::sync::Arc;
use std::time::Duration;

use socket2::{Domain, Protocol, Socket, Type};
use tokio::net::UdpSocket;
use tokio::sync::mpsc;
use tokio::time::Instant;

use crate::description::{DESCRIPTION_PATH, DEVICE_TYPE, Service};
use crate::logging::log;

pub const MULTICAST: Ipv4Addr = Ipv4Addr::new(239, 255, 255, 250);
pub const PORT: u16 = 1900;
const MAX_AGE: u32 = 1800;
const ANNOUNCE_EVERY: Duration = Duration::from_secs(600);
/// Answers waiting for their time, at most: a flood of searches is answered in part, by one task.
const PENDING: usize = 32;
/// An address gets one answer per second at most (a search for ssdp:all is 6 datagrams, to an address that may be
/// spoofed); and so many addresses at most in that second.
const PER_ADDRESS: Duration = Duration::from_secs(1);
const ADDRESSES: usize = 256;

/// An answer to a search, due at a random time under its MX.
struct Pending {
    due: Instant,
    to: SocketAddrV4,
    location: String,
    answers: Vec<(String, String)>,
}
/// The add-on's version in it (build_addon.py)
static SERVER: std::sync::LazyLock<String> =
    std::sync::LazyLock::new(|| format!("Linux UPnP/1.0 zilloscope-cast/{}", zilloscope_common::VERSION));

pub struct Ssdp {
    socket: UdpSocket,
    udn: String,
    http_port: u16,
}

/// (NT or ST, USN) of each thing announced: the root device, the device, its type, its services.
pub fn targets(udn: &str) -> Vec<(String, String)> {
    let mut out = vec![
        ("upnp:rootdevice".to_string(), format!("{udn}::upnp:rootdevice")),
        (udn.to_string(), udn.to_string()),
        (DEVICE_TYPE.to_string(), format!("{udn}::{DEVICE_TYPE}")),
    ];
    for service in Service::ALL {
        out.push((service.urn(), format!("{udn}::{}", service.urn())));
    }
    out
}

/// The targets that answer the search target `st`.
pub fn matching(udn: &str, st: &str) -> Vec<(String, String)> {
    targets(udn).into_iter().filter(|(nt, _)| st == "ssdp:all" || nt == st).collect()
}

/// The address of this machine on the way to `to` (no packet is sent).
pub fn local_address_toward(to: Ipv4Addr) -> Option<Ipv4Addr> {
    let socket = StdUdpSocket::bind((Ipv4Addr::UNSPECIFIED, 0)).ok()?;
    socket.connect((to, PORT)).ok()?;
    match socket.local_addr().ok()? {
        SocketAddr::V4(address) if !address.ip().is_unspecified() => Some(*address.ip()),
        _ => None,
    }
}

/// The headers of an M-SEARCH request, if it is one: (ST, MX).
pub fn parse_search(message: &str) -> Option<(String, u64)> {
    let mut lines = message.split("\r\n");
    if !lines.next()?.trim().eq_ignore_ascii_case("M-SEARCH * HTTP/1.1") {
        return None;
    }
    let mut st = None;
    let mut man = false;
    let mut mx = 1;
    for line in lines {
        let Some((name, value)) = line.split_once(':') else { continue };
        let value = value.trim();
        match name.trim().to_ascii_uppercase().as_str() {
            "ST" => st = Some(value.to_string()),
            "MAN" => man = value.trim_matches('"') == "ssdp:discover",
            "MX" => mx = value.parse().unwrap_or(1),
            _ => {}
        }
    }
    if !man {
        return None;
    }
    Some((st?, mx))
}

fn location(ip: Ipv4Addr, http_port: u16) -> String {
    format!("http://{ip}:{http_port}{DESCRIPTION_PATH}")
}

pub fn response(st: &str, usn: &str, location: &str) -> String {
    let server = SERVER.as_str();
    format!(
        "HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age={MAX_AGE}\r\nEXT:\r\nLOCATION: {location}\r\nSERVER: {server}\r\n\
         ST: {st}\r\nUSN: {usn}\r\n\r\n"
    )
}

pub fn notify(nt: &str, usn: &str, nts: &str, location: &str) -> String {
    let location = if nts == "ssdp:alive" {
        format!("CACHE-CONTROL: max-age={MAX_AGE}\r\nLOCATION: {location}\r\n")
    } else {
        String::new()
    };
    let server = SERVER.as_str();
    format!(
        "NOTIFY * HTTP/1.1\r\nHOST: {MULTICAST}:{PORT}\r\n{location}NT: {nt}\r\nNTS: {nts}\r\nSERVER: {server}\r\n\
         USN: {usn}\r\n\r\n"
    )
}

impl Ssdp {
    /// Joins the SSDP group on port `port` (PORT, except in the tests).
    pub fn bind(udn: &str, http_port: u16, port: u16) -> std::io::Result<Arc<Self>> {
        let socket = Socket::new(Domain::IPV4, Type::DGRAM, Some(Protocol::UDP))?;
        socket.set_reuse_address(true)?;
        #[cfg(unix)]
        socket.set_reuse_port(true)?;
        socket.bind(&SocketAddrV4::new(Ipv4Addr::UNSPECIFIED, port).into())?;
        socket.join_multicast_v4(&MULTICAST, &Ipv4Addr::UNSPECIFIED)?;
        socket.set_multicast_ttl_v4(2)?;
        socket.set_multicast_loop_v4(true)?;
        socket.set_nonblocking(true)?;
        let socket = UdpSocket::from_std(socket.into())?;
        Ok(Arc::new(Self { socket, udn: udn.to_string(), http_port }))
    }

    /// Announces the renderer now and every ANNOUNCE_EVERY, on the real network (not in the tests).
    pub async fn advertise(self: Arc<Self>) {
        let mut every = tokio::time::interval(ANNOUNCE_EVERY);
        loop {
            every.tick().await;
            self.announce("ssdp:alive").await;
            tokio::time::sleep(Duration::from_millis(200)).await;
            self.announce("ssdp:alive").await; // UDP is lossy: twice
        }
    }

    /// Answers searches until the end.
    pub async fn answer(self: Arc<Self>) {
        let (queue, pending) = mpsc::channel(PENDING);
        tokio::spawn(self.clone().reply(pending));
        let mut answered: HashMap<Ipv4Addr, Instant> = HashMap::new();
        let mut buffer = [0u8; 2048];
        loop {
            let (length, from) = match self.socket.recv_from(&mut buffer).await {
                Ok(received) => received,
                Err(error) => {
                    log(&format!("ssdp: {error}"));
                    tokio::time::sleep(Duration::from_secs(1)).await;
                    continue;
                }
            };
            let Some((st, mx)) = parse_search(&String::from_utf8_lossy(&buffer[..length])) else { continue };
            let SocketAddr::V4(from) = from else { continue };
            let answers = matching(&self.udn, &st);
            if answers.is_empty() {
                continue;
            }
            let now = Instant::now();
            answered.retain(|_, at| now.duration_since(*at) < PER_ADDRESS);
            if answered.contains_key(from.ip()) || answered.len() >= ADDRESSES {
                continue;
            }
            let Some(ip) = local_address_toward(*from.ip()) else { continue };
            // A random wait under MX (at most 1 s here), so that devices do not all answer at once.
            let nanos = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap_or_default();
            let wait = nanos.subsec_millis() as u64 % (mx.clamp(1, 5) * 200).min(1000);
            let due = now + Duration::from_millis(wait);
            let answer = Pending { due, to: from, location: location(ip, self.http_port), answers };
            if queue.try_send(answer).is_ok() {
                answered.insert(*from.ip(), now);
            }
        }
    }

    /// Sends the answers, each at its time.
    async fn reply(self: Arc<Self>, mut pending: mpsc::Receiver<Pending>) {
        while let Some(answer) = pending.recv().await {
            tokio::time::sleep_until(answer.due).await;
            for (nt, usn) in &answer.answers {
                let _ = self.socket.send_to(response(nt, usn, &answer.location).as_bytes(), answer.to).await;
            }
        }
    }

    /// NOTIFY for every target, on the interface of the default route to the group.
    pub async fn announce(&self, nts: &str) {
        let ip = local_address_toward(MULTICAST).unwrap_or(Ipv4Addr::LOCALHOST);
        let location = location(ip, self.http_port);
        for (nt, usn) in targets(&self.udn) {
            let message = notify(&nt, &usn, nts, &location);
            let _ = self.socket.send_to(message.as_bytes(), (MULTICAST, PORT)).await;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const UDN: &str = "uuid:12345678-1234-4234-8234-123456789abc";

    #[test]
    fn searches_and_answers() {
        let search = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 4\r\n\
                      ST: urn:schemas-upnp-org:device:MediaRenderer:1\r\n\r\n";
        let (st, mx) = parse_search(search).unwrap();
        assert_eq!(mx, 4);
        assert_eq!(matching(UDN, &st), [(DEVICE_TYPE.to_string(), format!("{UDN}::{DEVICE_TYPE}"))]);
        assert_eq!(matching(UDN, "ssdp:all").len(), 6);
        assert!(matching(UDN, "urn:schemas-upnp-org:device:MediaRenderer:2").is_empty());
        assert_eq!(matching(UDN, UDN)[0].1, UDN);
        assert!(parse_search("M-SEARCH * HTTP/1.1\r\nST: ssdp:all\r\n\r\n").is_none(), "MAN is required");
        assert!(parse_search(&notify("upnp:rootdevice", UDN, "ssdp:alive", "http://x")).is_none());
        let answer = response(&st, "usn", "http://10.0.0.2:8772/description.xml");
        assert!(answer.starts_with("HTTP/1.1 200 OK\r\n") && answer.contains("\r\nLOCATION: http://10.0.0.2:8772/"));
        let bye = notify("upnp:rootdevice", UDN, "ssdp:byebye", "http://x");
        assert!(!bye.contains("LOCATION") && bye.contains("NTS: ssdp:byebye"));
    }

    #[tokio::test]
    async fn answers_a_search_with_the_address_that_reaches_the_asker() {
        let ssdp = Ssdp::bind(UDN, 8772, 0).unwrap();
        let port = ssdp.socket.local_addr().unwrap().port();
        tokio::spawn(ssdp.answer()); // no announcement: the test stays off the network
        let asker = UdpSocket::bind("127.0.0.1:0").await.unwrap();
        let search = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: upnp:rootdevice\r\n\r\n";
        asker.send_to(search.as_bytes(), ("127.0.0.1", port)).await.unwrap();
        let mut buffer = [0u8; 1024];
        let length = tokio::time::timeout(Duration::from_secs(2), asker.recv(&mut buffer)).await.unwrap().unwrap();
        let answer = String::from_utf8_lossy(&buffer[..length]);
        assert!(answer.contains("LOCATION: http://127.0.0.1:8772/description.xml\r\n"), "{answer}");
        assert!(answer.contains(&format!("USN: {UDN}::upnp:rootdevice\r\n")));
        // The same address again within the second: no answer
        for _ in 0..5 {
            asker.send_to(search.as_bytes(), ("127.0.0.1", port)).await.unwrap();
        }
        let more = tokio::time::timeout(Duration::from_millis(1500), asker.recv(&mut buffer)).await;
        assert!(more.is_err(), "one answer per address and per second");
    }
}
