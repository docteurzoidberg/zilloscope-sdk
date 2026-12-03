//! The values of the add-on's options (/data/options.json, written by the Supervisor), read the same way by the relay
//! and the cast: an empty or null value is left out, a number may come as text, a file that exists but cannot be
//! read is an error (not a silent fallback to the defaults).

use std::net::IpAddr;
use std::path::Path;

use serde_json::{Map, Value};

use crate::e131::E131_PORT;

/// E1.31's last universe.
pub const MAX_UNIVERSE: usize = 63999;

/// The options of `options_file`; none when it does not exist.
pub fn read(options_file: &Path) -> Result<Map<String, Value>, String> {
    match std::fs::read_to_string(options_file) {
        Ok(text) => serde_json::from_str(&text).map_err(|error| format!("{}: {error}", options_file.display())),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => Ok(Map::new()),
        Err(error) => Err(format!("{}: {error}", options_file.display())),
    }
}

/// A value given: not empty, not null.
pub fn given(value: Option<&Value>) -> Option<&Value> {
    value.filter(|v| **v != Value::String(String::new()) && !v.is_null())
}

pub fn text(value: &Value) -> String {
    match value {
        Value::String(s) => s.clone(),
        other => other.to_string(),
    }
}

pub fn number<T: std::str::FromStr>(value: &Value) -> Result<T, String> {
    let text = text(value);
    text.trim().parse().map_err(|_| format!("not a valid number: {text}"))
}

pub fn flag(value: &Value) -> bool {
    matches!(value, Value::Bool(true)) || matches!(text(value).as_str(), "true" | "1")
}

/// A display's name in lowercase letters, digits and '_': the path of its card WebSocket (/ws/<slug>) and of its
/// gallery (/gallery/<slug>), and the name of its cast's files. tools/zstool/addon_options.py makes the same.
pub fn slug(name: &str) -> String {
    let mut out = String::new();
    for c in name.trim().to_lowercase().chars() {
        if c.is_ascii_alphanumeric() {
            out.push(c);
        } else if !out.ends_with('_') {
            out.push('_');
        }
    }
    out.trim_matches('_').to_string()
}

/// A target "host[:port]", the port defaulting to the E1.31 port (checked when the options are read: host_port).
pub fn split_target(target: &str) -> (String, u16) {
    host_port(target, E131_PORT).unwrap_or_else(|_| (target.to_string(), E131_PORT))
}

/// "host[:port]": a name or an address (an IPv6 one within [ ] when a port follows), `default` without a port; why
/// not, for a text that is not one (a URL, a port that is not a number).
pub fn host_port(text: &str, default: u16) -> Result<(String, u16), String> {
    let text = text.trim();
    if text.contains("://") || text.contains('/') {
        return Err("a host or host:port, not a URL (no http://, no path)".into());
    }
    let (host, port) = if let Some(rest) = text.strip_prefix('[') {
        let (host, after) = rest.split_once(']').ok_or("an IPv6 address without its closing ]")?;
        match after {
            "" => (host, None),
            _ => (host, Some(after.strip_prefix(':').ok_or("after ], :port or nothing")?)),
        }
    } else if text.matches(':').count() > 1 {
        (text, None) // an IPv6 address alone
    } else {
        match text.split_once(':') {
            Some((host, port)) => (host, Some(port)),
            None => (text, None),
        }
    };
    if host.is_empty() || host.contains(char::is_whitespace) {
        return Err("no host".into());
    }
    let port = match port {
        Some(port) => port.parse::<u16>().ok().filter(|&p| p > 0).ok_or(format!("{port}: not a port (1 to 65535)"))?,
        None => default,
    };
    Ok((host.to_string(), port))
}

/// The machines allowed to send E1.31 and to change things over HTTP (option `allowed_sources`: addresses and CIDR
/// blocks, a list or a text separated by commas). Empty: the whole network, as E1.31 itself (it has no
/// authentication). The machine itself (the loopback) always: the cast sends its packets to the relay there.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Sources(Vec<(IpAddr, u8)>);

impl Sources {
    pub fn parse(value: &Value) -> Result<Self, String> {
        let items: Vec<String> = match value {
            Value::Array(items) => items.iter().map(text).collect(),
            other => text(other).split(',').map(str::to_string).collect(),
        };
        let mut blocks = Vec::new();
        for item in items.iter().map(|item| item.trim()).filter(|item| !item.is_empty()) {
            let (address, bits) = match item.split_once('/') {
                Some((address, bits)) => (address, Some(bits)),
                None => (item, None),
            };
            let address: IpAddr =
                address.trim().parse().map_err(|_| format!("{item}: not an address or a CIDR block"))?;
            let most = if address.is_ipv4() { 32 } else { 128 };
            let bits = match bits {
                Some(bits) => bits.trim().parse::<u8>().ok().filter(|b| *b <= most),
                None => Some(most),
            };
            let bits = bits.ok_or_else(|| format!("{item}: a prefix of 0 to {most} bits"))?;
            blocks.push((address, bits));
        }
        Ok(Self(blocks))
    }

    pub fn permits(&self, address: IpAddr) -> bool {
        let address = match address {
            IpAddr::V6(v6) => v6.to_ipv4_mapped().map_or(address, IpAddr::V4),
            v4 => v4,
        };
        self.0.is_empty() || address.is_loopback() || self.0.iter().any(|&(block, bits)| within(address, block, bits))
    }

    pub fn is_empty(&self) -> bool {
        self.0.is_empty()
    }
}

/// The names the add-on answers to (option host_names: a list, or a text separated by commas), besides the ones it
/// always knows: an IP address, localhost, a name in .local (mDNS). A request for another name (its Host header) is
/// refused: a site whose name was made to point at this machine (DNS rebinding) would otherwise read the add-on as
/// its own. Names in any case.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Hosts(Vec<String>);

impl Hosts {
    pub fn parse(value: &Value) -> Result<Self, String> {
        let items: Vec<String> = match value {
            Value::Array(items) => items.iter().map(text).collect(),
            other => text(other).split(',').map(str::to_string).collect(),
        };
        let mut names = Vec::new();
        for item in items.iter().map(|item| item.trim().to_ascii_lowercase()).filter(|item| !item.is_empty()) {
            let valid = item
                .split('.')
                .all(|label| !label.is_empty() && label.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-'));
            if !valid {
                return Err(format!("{item}: not a host name"));
            }
            names.push(item);
        }
        Ok(Self(names))
    }

    /// Whether `host` (a Host header: a name or an address, with its port or not) is one of this machine's.
    pub fn knows(&self, host: &str) -> bool {
        let host = host.trim();
        // The name without its port: [v6]:port, v4:port, name:port
        let name = match host.strip_prefix('[') {
            Some(rest) => rest.split(']').next().unwrap_or_default(),
            None if host.matches(':').count() == 1 => host.split(':').next().unwrap_or_default(),
            None => host,
        };
        let name = name.trim_end_matches('.').to_ascii_lowercase();
        name.parse::<IpAddr>().is_ok()
            || name == "localhost"
            || (name.ends_with(".local") && name.len() > ".local".len())
            || self.0.contains(&name)
    }
}

fn within(address: IpAddr, block: IpAddr, bits: u8) -> bool {
    match (address, block) {
        (IpAddr::V4(a), IpAddr::V4(b)) => {
            let mask = u32::MAX.checked_shl(32 - u32::from(bits)).unwrap_or(0);
            u32::from(a) & mask == u32::from(b) & mask
        }
        (IpAddr::V6(a), IpAddr::V6(b)) => {
            let mask = u128::MAX.checked_shl(128 - u32::from(bits)).unwrap_or(0);
            u128::from(a) & mask == u128::from(b) & mask
        }
        _ => false,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn allowed_sources() {
        let ip = |text: &str| text.parse::<IpAddr>().unwrap();
        assert!(Sources::default().permits(ip("203.0.113.9")), "empty: every source");
        let lan = Sources::parse(&Value::String("192.168.77.0/24, 10.0.0.5, fd00::/8".into())).unwrap();
        assert!(lan.permits(ip("192.168.77.66")) && lan.permits(ip("10.0.0.5")) && lan.permits(ip("fd12::1")));
        assert!(!lan.permits(ip("192.168.78.1")) && !lan.permits(ip("10.0.0.6")) && !lan.permits(ip("2001:db8::1")));
        assert!(lan.permits(ip("127.0.0.1")) && lan.permits(ip("::1")), "the machine itself always");
        assert!(lan.permits(ip("::ffff:192.168.77.3")), "an IPv4 address seen through IPv6");
        let all = Sources::parse(&serde_json::json!(["0.0.0.0/0"])).unwrap();
        assert!(all.permits(ip("203.0.113.9")) && !all.permits(ip("2001:db8::1")));
        for wrong in ["192.168.77.0/33", "zillominee.local", "10.0.0.0/x"] {
            assert!(Sources::parse(&Value::String(wrong.into())).is_err(), "{wrong}");
        }
    }

    #[test]
    fn host_names() {
        let none = Hosts::default();
        for known in [
            "192.168.77.66",
            "192.168.77.66:8771",
            "[fe80::1]:8772",
            "fe80::1",
            "localhost:8771",
            "homeassistant.local:8771",
            "HomeAssistant.Local",
            "homeassistant.local.",
        ] {
            assert!(none.knows(known), "{known}");
        }
        for unknown in ["rebind.example:8771", "local", ".local", "homeassistant", "ha.lan", ""] {
            assert!(!none.knows(unknown), "{unknown}");
        }
        let mine = Hosts::parse(&Value::String("ha.lan, Home.Example.org".into())).unwrap();
        assert!(mine.knows("ha.lan:8771") && mine.knows("home.example.org") && !mine.knows("other.lan"));
        assert_eq!(Hosts::parse(&serde_json::json!(["ha.lan"])).unwrap(), Hosts(vec!["ha.lan".into()]));
        for wrong in ["ha lan", "ha..lan", "http://ha.lan", "ha.lan:8123"] {
            assert!(Hosts::parse(&Value::String(wrong.into())).is_err(), "{wrong}");
        }
    }

    #[test]
    fn values() {
        assert_eq!(number::<u16>(&Value::String(" 42 ".into())), Ok(42));
        assert!(number::<u16>(&Value::String("eighty".into())).is_err());
        assert!(flag(&Value::Bool(true)) && flag(&Value::String("1".into())) && !flag(&Value::Bool(false)));
        assert_eq!(given(Some(&Value::String(String::new()))), None);
        assert_eq!(given(Some(&Value::Null)), None);
    }

    #[test]
    fn slugs_and_targets() {
        assert_eq!(slug("  Zillominee Sim! "), "zillominee_sim");
        assert_eq!(slug("Écran"), "cran");
        assert_eq!(split_target("dev.local"), ("dev.local".into(), 5568));
        assert_eq!(split_target("10.0.0.5:6000"), ("10.0.0.5".into(), 6000));
    }

    #[test]
    fn hosts_and_ports() {
        assert_eq!(host_port("zillominee.local", 5568), Ok(("zillominee.local".into(), 5568)));
        assert_eq!(host_port(" 10.0.0.5:6000 ", 5568), Ok(("10.0.0.5".into(), 6000)));
        assert_eq!(host_port("[fe80::1]:81", 80), Ok(("fe80::1".into(), 81)));
        assert_eq!(host_port("[fe80::1]", 80), Ok(("fe80::1".into(), 80)));
        assert_eq!(host_port("fe80::1", 80), Ok(("fe80::1".into(), 80)));
        for wrong in [
            "zillominee.local:5586x",
            "http://zillominee.local",
            "host/path",
            "",
            ":81",
            "h:0",
            "h:70000",
            "[fe80::1",
            "[fe80::1]x",
        ] {
            assert!(host_port(wrong, 80).is_err(), "{wrong}");
        }
    }

    #[test]
    fn options_files() {
        assert!(read(Path::new("/nonexistent/options.json")).unwrap().is_empty());
        assert!(read(Path::new("/")).is_err(), "a directory is not an options file");
    }
}
