//! Relay settings: defaults, then /data/options.json (Home Assistant add-on options), then ZS_RELAY_<NAME>
//! environment variables.
//!
//! Several displays: `displays` is a list, one entry per display (name, target, width, height, universe,
//! device_universe), the other options being shared (listen_port, multicast, ws_port, max_fps). Each display takes
//! its own range of universes on the relay's input, from `universe`; the ranges must not overlap. Its packets go on
//! to its targets renumbered from `device_universe` (default: `universe`), the universe the device listens on.
//!
//! One display (the older options, and the environment of the tests and tools): width, height, universe and
//! targets at the top level, the display being named `display`.

use std::path::Path;

use serde_json::Value;

use crate::e131::{E131_PORT, universe_count};
use zilloscope_common::options::{Hosts, MAX_UNIVERSE, Sources, flag, number, text};
pub use zilloscope_common::options::{host_port, slug, split_target};

#[derive(Clone, Debug, PartialEq)]
pub struct Display {
    /// Name shown in the logs; its lowercase form names its card WebSocket (/ws/<slug>).
    pub name: String,
    pub width: u32,
    pub height: u32,
    /// First universe on the relay's input.
    pub universe: u16,
    /// First universe of the forwarded packets, as the device's `e131_universe`.
    pub device_universe: u16,
    /// "host[:port]": where the packets go on (the device, its simulator).
    pub targets: Vec<String>,
    /// "host[:port]": the device's web server (zilloscope_web), where the relay fetches the paint mode's drawing for
    /// the cards; by default the first target's host, port 80.
    pub web: Option<String>,
    /// The add-on keeps images for the display's web page (gallery.rs).
    pub gallery: bool,
}

impl Display {
    /// Lowercase letters, digits and '_': the card WebSocket path /ws/<slug>.
    pub fn slug(&self) -> String {
        slug(&self.name)
    }

    pub fn last_universe(&self) -> u16 {
        let count = universe_count((self.width * self.height) as usize);
        (self.universe as usize + count - 1).min(u16::MAX as usize) as u16
    }

    /// The device's web server, host and port (`web` checked when the options are read).
    pub fn web_address(&self) -> Option<(String, u16)> {
        match &self.web {
            Some(web) => host_port(web, 80).ok(),
            None => self.targets.first().map(|t| (split_target(t).0, 80)),
        }
    }

    pub fn has_universe(&self, universe: u16) -> bool {
        universe >= self.universe && universe <= self.last_universe()
    }
}

impl Default for Display {
    fn default() -> Self {
        Self {
            name: "display".into(),
            width: 192,
            height: 64,
            universe: 1,
            device_universe: 1,
            targets: Vec::new(),
            web: None,
            gallery: false,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct Config {
    pub displays: Vec<Display>,
    /// E1.31 in.
    pub listen_port: u16,
    /// Also join the multicast group of each universe.
    pub multicast: bool,
    /// WebSocket and status.
    pub ws_port: u16,
    /// Frames sent to the cards, at most.
    pub max_fps: u32,
    /// The machines that may send E1.31 and change the galleries (empty: all; options::Sources).
    pub allowed_sources: Sources,
    /// The names of this machine, besides its addresses, localhost and .local (options::Hosts).
    pub host_names: Hosts,
}

impl Default for Config {
    fn default() -> Self {
        Self {
            displays: vec![Display::default()],
            listen_port: E131_PORT,
            multicast: false,
            ws_port: 8771,
            max_fps: 30,
            allowed_sources: Sources::default(),
            host_names: Hosts::default(),
        }
    }
}

/// Options of the single display form, and the shared ones.
const SINGLE: [&str; 4] = ["width", "height", "universe", "targets"];
const SHARED: [&str; 6] = ["listen_port", "multicast", "ws_port", "max_fps", "allowed_sources", "host_names"];

impl Config {
    /// Reads `options_file` (if present) and the environment, given as a lookup function for the tests.
    pub fn load(options_file: &Path, env: impl Fn(&str) -> Option<String>) -> Result<Self, String> {
        // No file: defaults and environment. A file that cannot be read is an error, not a silent fallback to the
        // defaults (the Supervisor writes it readable by root only).
        let options = zilloscope_common::options::read(options_file)?;
        let lookup = |name: &str| -> Option<Value> {
            match env(&format!("ZS_RELAY_{}", name.to_uppercase())) {
                Some(text) => Some(Value::String(text)),
                None => options.get(name).cloned(),
            }
            .filter(|value| *value != Value::String(String::new()) && !value.is_null())
        };
        let mut config = Self::default();
        for name in SHARED {
            if let Some(value) = lookup(name) {
                config.set_shared(name, &value).map_err(|error| format!("option {name}: {error}"))?;
            }
        }
        match options.get("displays") {
            Some(Value::Array(entries)) if !entries.is_empty() => {
                config.displays = entries
                    .iter()
                    .enumerate()
                    .map(|(index, entry)| display(entry).map_err(|error| format!("displays[{index}]: {error}")))
                    .collect::<Result<_, _>>()?;
            }
            _ => {
                let single = &mut config.displays[0];
                for name in SINGLE {
                    if let Some(value) = lookup(name) {
                        set_display(single, name, &value).map_err(|error| format!("option {name}: {error}"))?;
                    }
                }
                single.device_universe = single.universe;
            }
        }
        config.check()?;
        Ok(config)
    }

    fn set_shared(&mut self, name: &str, value: &Value) -> Result<(), String> {
        match name {
            "multicast" => self.multicast = flag(value),
            "listen_port" => self.listen_port = number(value)?,
            "ws_port" => self.ws_port = number(value)?,
            "max_fps" => self.max_fps = number(value)?,
            "allowed_sources" => self.allowed_sources = Sources::parse(value)?,
            "host_names" => self.host_names = Hosts::parse(value)?,
            _ => unreachable!(),
        }
        Ok(())
    }

    fn check(&self) -> Result<(), String> {
        if self.max_fps == 0 {
            return Err("max_fps must be above 0".into());
        }
        for (index, display) in self.displays.iter().enumerate() {
            if display.width == 0 || display.height == 0 || display.universe == 0 || display.device_universe == 0 {
                return Err(format!("{}: width, height and universes must be above 0", display.name));
            }
            if display.slug().is_empty() {
                return Err(format!("displays[{index}]: a name with letters or digits is needed"));
            }
            for target in &display.targets {
                host_port(target, E131_PORT).map_err(|why| format!("{}: target {target}: {why}", display.name))?;
            }
            if let Some(web) = &display.web {
                host_port(web, 80).map_err(|why| format!("{}: web {web}: {why}", display.name))?;
            }
            let last = display.universe as usize + universe_count((display.width * display.height) as usize) - 1;
            if last > MAX_UNIVERSE {
                return Err(format!(
                    "{}: universes {} to {last}, beyond {MAX_UNIVERSE} (E1.31's last): a lower universe",
                    display.name, display.universe
                ));
            }
            for other in &self.displays[..index] {
                if other.slug() == display.slug() {
                    return Err(format!("two displays named {}", display.name));
                }
                if display.universe <= other.last_universe() && other.universe <= display.last_universe() {
                    return Err(format!(
                        "{} (universes {}-{}) and {} (universes {}-{}) overlap: give each its own range",
                        other.name,
                        other.universe,
                        other.last_universe(),
                        display.name,
                        display.universe,
                        display.last_universe()
                    ));
                }
            }
        }
        Ok(())
    }

    /// The display whose input range holds `universe`.
    pub fn display_of(&self, universe: u16) -> Option<usize> {
        self.displays.iter().position(|d| d.has_universe(universe))
    }
}

fn display(entry: &Value) -> Result<Display, String> {
    let Value::Object(fields) = entry else { return Err("not a mapping".into()) };
    let mut display = Display::default();
    let mut device_universe = None;
    for (name, value) in fields {
        if *value == Value::String(String::new()) || value.is_null() {
            continue;
        }
        match name.as_str() {
            "name" => display.name = text(value).trim().to_string(),
            "target" => set_display(&mut display, "targets", value)?,
            "device_universe" => device_universe = Some(number(value)?),
            "web" => display.web = Some(text(value).trim().to_string()),
            "gallery" => display.gallery = flag(value),
            "width" | "height" | "universe" => set_display(&mut display, name, value)?,
            "cast" | "priority" | "fps" | "fit" => {} // the cast service's own options
            // A misspelt key would be lost without a word (a gallery never shown, a universe never followed)
            _ => return Err(format!("unknown option {name}")),
        }
    }
    display.device_universe = device_universe.unwrap_or(display.universe);
    Ok(display)
}

fn set_display(display: &mut Display, name: &str, value: &Value) -> Result<(), String> {
    match name {
        "targets" => {
            let items: Vec<String> = match value {
                Value::Array(items) => items.iter().map(text).collect(),
                other => text(other).split(',').map(str::to_string).collect(),
            };
            display.targets = items.into_iter().map(|t| t.trim().to_string()).filter(|t| !t.is_empty()).collect();
        }
        "width" => display.width = number(value)?,
        "height" => display.height = number(value)?,
        "universe" => display.universe = number(value)?,
        _ => unreachable!(),
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn none(_: &str) -> Option<String> {
        None
    }

    fn options(name: &str, text: &str) -> std::path::PathBuf {
        let dir = std::env::temp_dir().join(format!("zilloscope-relay-test-{}-{name}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("options.json");
        std::fs::write(&file, text).unwrap();
        file
    }

    #[test]
    fn defaults_without_options() {
        let config = Config::load(Path::new("/nonexistent/options.json"), none).unwrap();
        assert_eq!(config, Config::default());
    }

    #[test]
    fn single_display_options_then_environment() {
        let file = options(
            "single",
            r#"{"targets": ["10.0.0.5", " dev.local:6000 "], "multicast": true, "max_fps": 20, "universe": ""}"#,
        );
        let config = Config::load(&file, |name| match name {
            "ZS_RELAY_MAX_FPS" => Some("25".into()),
            _ => None,
        })
        .unwrap();
        assert_eq!(config.displays[0].targets, vec!["10.0.0.5", "dev.local:6000"]);
        assert!(config.multicast);
        assert_eq!(config.max_fps, 25);
        assert_eq!(config.displays[0].universe, 1);
        let config = Config::load(&file, |name| (name == "ZS_RELAY_TARGETS").then(|| "a, b:1234,".into())).unwrap();
        assert_eq!(config.displays[0].targets, vec!["a", "b:1234"]);
        assert!(Config::load(&file, |name| (name == "ZS_RELAY_WS_PORT").then(|| "eighty".into())).is_err());
        assert!(Config::load(file.parent().unwrap(), none).is_err(), "a directory is not an options file");
    }

    #[test]
    fn several_displays() {
        let file = options(
            "several",
            r#"{"displays": [
            {"name": "Megazillo", "target": "10.0.0.5", "width": 192, "height": 64, "universe": 1, "fit": "fill"},
            {"name": "Zillominee", "target": "zillominee.local, pc:5570", "width": 35, "height": 25,
             "universe": 101, "device_universe": 1, "web": "pc:8781", "gallery": true}], "ws_port": 9000}"#,
        );
        let config = Config::load(&file, none).unwrap();
        assert_eq!(config.ws_port, 9000);
        let [mega, mini] = &config.displays[..] else { panic!() };
        assert_eq!(
            (mega.slug(), mega.universe, mega.last_universe(), mega.device_universe),
            ("megazillo".into(), 1, 73, 1)
        );
        assert_eq!(
            (mini.slug(), mini.universe, mini.last_universe(), mini.device_universe),
            ("zillominee".into(), 101, 106, 1)
        );
        assert_eq!(mini.targets, vec!["zillominee.local", "pc:5570"]);
        assert_eq!(mega.web_address(), Some(("10.0.0.5".into(), 80)), "the web server: the first target's host");
        assert_eq!(mini.web_address(), Some(("pc".into(), 8781)));
        assert_eq!(Display::default().web_address(), None);
        assert_eq!((mega.gallery, mini.gallery), (false, true));
        assert_eq!((config.display_of(73), config.display_of(74), config.display_of(106)), (Some(0), None, Some(1)));
    }

    #[test]
    fn overlapping_or_twin_displays_are_refused() {
        let overlap = options(
            "overlap",
            r#"{"displays": [{"name": "A", "width": 192, "height": 64, "universe": 1},
            {"name": "B", "width": 35, "height": 25, "universe": 70}]}"#,
        );
        let error = Config::load(&overlap, none).unwrap_err();
        assert!(error.contains("overlap"), "{error}");
        let twins =
            options("twins", r#"{"displays": [{"name": "Zillo", "universe": 1}, {"name": "zillo", "universe": 200}]}"#);
        assert!(Config::load(&twins, none).unwrap_err().contains("two displays"));
    }

    #[test]
    fn allowed_sources_read() {
        let file = options(
            "sources",
            r#"{"allowed_sources": ["192.168.77.0/24"], "displays": [{"name": "A", "universe": 1}]}"#,
        );
        let config = Config::load(&file, none).unwrap();
        assert!(config.allowed_sources.permits("192.168.77.9".parse().unwrap()));
        assert!(!config.allowed_sources.permits("192.168.78.9".parse().unwrap()));
        let wrong = options("sources_wrong", r#"{"allowed_sources": "192.168.77.0/40"}"#);
        assert!(Config::load(&wrong, none).unwrap_err().contains("option allowed_sources"));
    }

    #[test]
    fn unknown_keys_of_a_display_refused() {
        let cast = options(
            "cast_keys",
            r#"{"displays": [{"name": "A", "width": 35, "height": 25, "universe": 1,
            "cast": false, "priority": 120, "fps": 25, "fit": "fill"}]}"#,
        );
        assert!(Config::load(&cast, none).is_ok(), "the cast's own options");
        let misspelt = options(
            "misspelt",
            r#"{"displays": [{"name": "A", "width": 35, "height": 25, "universe": 1,
            "device_univers": 2}]}"#,
        );
        let error = Config::load(&misspelt, none).unwrap_err();
        assert!(error.contains("displays[0]: unknown option device_univers"), "{error}");
    }

    #[test]
    fn targets_and_web_pages_checked() {
        let good = options(
            "hosts",
            r#"{"displays": [{"name": "Z", "universe": 1, "target": ["z.local", "[fe80::1]:5570"],
            "web": "z.local:8080"}]}"#,
        );
        let config = Config::load(&good, none).unwrap();
        assert_eq!(config.displays[0].web_address(), Some(("z.local".into(), 8080)));
        for (key, value, said) in [
            ("target", "z.local:5586x", "Z: target z.local:5586x: 5586x: not a port"),
            ("web", "http://z.local", "Z: web http://z.local: a host or host:port, not a URL"),
        ] {
            let file = options(
                &format!("wrong_{key}"),
                &format!(r#"{{"displays": [{{"name": "Z", "universe": 1, "{key}": "{value}"}}]}}"#),
            );
            let error = Config::load(&file, none).unwrap_err();
            assert!(error.contains(said), "{error}");
        }
    }

    #[test]
    fn universes_beyond_e131_refused() {
        // Megazillo needs 73 universes: from 63927 it ends on 63999, from 63990 beyond
        let fits = options("fits", r#"{"displays": [{"name": "M", "width": 192, "height": 64, "universe": 63927}]}"#);
        assert!(Config::load(&fits, none).is_ok());
        let beyond =
            options("beyond", r#"{"displays": [{"name": "M", "width": 192, "height": 64, "universe": 63990}]}"#);
        let error = Config::load(&beyond, none).unwrap_err();
        assert!(error.contains("beyond 63999"), "{error}");
    }

    #[test]
    fn targets_default_to_the_e131_port() {
        assert_eq!(split_target("dev.local"), ("dev.local".into(), 5568));
        assert_eq!(split_target("10.0.0.5:6000"), ("10.0.0.5".into(), 6000));
    }
}
