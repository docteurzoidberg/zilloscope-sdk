//! Service settings: defaults, then /data/options.json (Home Assistant add-on options), then ZS_CAST_<NAME>
//! environment variables. Same rules as the relay's settings (relay/src/config.rs): an empty or null value is left
//! out, and an options file that exists but cannot be read is an error.
//!
//! Several displays (`displays`, a list: relay/src/config.rs): one renderer per display, each in its own process
//! (main.rs), told its entry by ZS_CAST_DISPLAY (0, 1…). Its settings are the shared options (priority, fps, fit),
//! then its entry's (name, universe, width, height, priority, fps, fit); it casts to the add-on's relay
//! (127.0.0.1:listen_port, on the display's input universes), on HTTP port http_port + its index, and keeps its
//! CID in data_dir/<name>.

use std::path::{Path, PathBuf};

use serde_json::Value;

use crate::e131::{E131_PORT, MAX_PRIORITY, universe_count};
use crate::player::Fit;

/// The relay's WebSocket port when the options do not give one (relay/src/config.rs).
const RELAY_WS_PORT: u16 = 8771;
/// E1.31's last universe.
const MAX_UNIVERSE: u16 = 63999;

#[derive(Clone, Debug, PartialEq)]
pub struct Config {
    /// Name shown in Home Assistant and the apps (the DLNA renderer's friendly name).
    pub name: String,
    /// "host[:port]": the relay, or the device without a relay. Empty: nowhere yet.
    pub target: String,
    /// First universe, as the device's `e131_universe`.
    pub universe: u16,
    pub width: u32,
    pub height: u32,
    /// sACN priority of what is cast (the standard's default is 100).
    pub priority: u8,
    /// Frames sent per second.
    pub fps: u32,
    /// How pictures of another shape fill the display.
    pub fit: Fit,
    /// Where the CID is kept: /data in the add-on.
    pub data_dir: PathBuf,
    /// The renderer's HTTP port: UPnP descriptions, control and events.
    pub http_port: u16,
}

impl Default for Config {
    fn default() -> Self {
        Self {
            name: "Zilloscope".into(),
            target: String::new(),
            universe: 1,
            width: 192,
            height: 64,
            priority: 150,
            fps: 30,
            fit: Fit::Contain,
            data_dir: default_data_dir(),
            http_port: 8772,
        }
    }
}

fn default_data_dir() -> PathBuf {
    if Path::new("/data").is_dir() {
        return PathBuf::from("/data");
    }
    match std::env::var_os("HOME") {
        Some(home) => PathBuf::from(home).join(".local/share/zilloscope-cast"),
        None => PathBuf::from("."),
    }
}

const NAMES: [&str; 10] =
    ["name", "target", "universe", "width", "height", "priority", "fps", "fit", "data_dir", "http_port"];

/// A display entry's own options, over the shared ones.
const DISPLAY_NAMES: [&str; 7] = ["name", "universe", "width", "height", "priority", "fps", "fit"];
/// Shared options of the several displays form (the others belong to the relay, or to each display).
const SHARED_NAMES: [&str; 5] = ["priority", "fps", "fit", "data_dir", "http_port"];

fn read_options(options_file: &Path) -> Result<serde_json::Map<String, Value>, String> {
    match std::fs::read_to_string(options_file) {
        Ok(text) => serde_json::from_str(&text).map_err(|error| format!("{}: {error}", options_file.display())),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => Ok(serde_json::Map::new()),
        Err(error) => Err(format!("{}: {error}", options_file.display())),
    }
}

fn displays(options: &serde_json::Map<String, Value>) -> &[Value] {
    match options.get("displays") {
        Some(Value::Array(entries)) => entries,
        _ => &[],
    }
}

fn given(value: Option<&Value>) -> Option<&Value> {
    value.filter(|v| **v != Value::String(String::new()) && !v.is_null())
}

/// The renderers `serve` runs: None for the single display form (no list); else the index of each display whose
/// `cast` is not false, none at all when the shared `cast` is false.
pub fn renderers(options_file: &Path) -> Result<Option<Vec<usize>>, String> {
    let options = read_options(options_file)?;
    let entries = displays(&options);
    if entries.is_empty() {
        return Ok(None);
    }
    if options.get("cast") == Some(&Value::Bool(false)) {
        return Ok(Some(Vec::new()));
    }
    Ok(Some(
        entries
            .iter()
            .enumerate()
            .filter(|(_, entry)| entry.get("cast") != Some(&Value::Bool(false)))
            .map(|(index, _)| index)
            .collect(),
    ))
}

fn slug(name: &str) -> String {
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

impl Config {
    /// Reads `options_file` (if present) and the environment, given as a lookup function for the tests.
    pub fn load(options_file: &Path, env: impl Fn(&str) -> Option<String>) -> Result<Self, String> {
        let options = read_options(options_file)?;
        let mut config = Self::default();
        let entries = displays(&options);
        if entries.is_empty() {
            for name in NAMES {
                if let Some(value) = given(options.get(name)) {
                    config.set(name, value).map_err(|error| format!("option {name}: {error}"))?;
                }
            }
        } else {
            let index: usize = env("ZS_CAST_DISPLAY")
                .ok_or("several displays: ZS_CAST_DISPLAY names the renderer's entry (serve starts them all)")?
                .trim()
                .parse()
                .map_err(|_| "ZS_CAST_DISPLAY: not an index".to_string())?;
            let entry = entries.get(index).ok_or(format!("ZS_CAST_DISPLAY: no display {index}"))?;
            for name in SHARED_NAMES {
                if let Some(value) = given(options.get(name)) {
                    config.set(name, value).map_err(|error| format!("option {name}: {error}"))?;
                }
            }
            for name in DISPLAY_NAMES {
                if let Some(value) = given(entry.get(name)) {
                    config.set(name, value).map_err(|error| format!("displays[{index}].{name}: {error}"))?;
                }
            }
            let listen_port = given(options.get("listen_port")).map(number::<u16>).transpose()?.unwrap_or(E131_PORT);
            config.target = format!("127.0.0.1:{listen_port}");
            config.http_port = config.http_port.checked_add(index as u16).ok_or("http_port too high")?;
            // The relay's ports, in the same options: a renderer on one of them could not open it
            let ws_port = given(options.get("ws_port")).map(number::<u16>).transpose()?.unwrap_or(RELAY_WS_PORT);
            if config.http_port == ws_port || config.http_port == listen_port {
                return Err(format!(
                    "displays[{index}]: its renderer's port, http_port + {index} = {}, is the relay's \
                     (ws_port {ws_port}, listen_port {listen_port}): choose another http_port",
                    config.http_port
                ));
            }
            config.data_dir = config.data_dir.join(slug(&config.name));
        }
        for name in NAMES {
            if let Some(text) = env(&format!("ZS_CAST_{}", name.to_uppercase())).filter(|t| !t.is_empty()) {
                config.set(name, &Value::String(text)).map_err(|error| format!("option {name}: {error}"))?;
            }
        }
        config.check()?;
        Ok(config)
    }

    pub fn set(&mut self, name: &str, value: &Value) -> Result<(), String> {
        match name {
            "name" => self.name = text(value).trim().to_string(),
            "target" => self.target = text(value).trim().to_string(),
            "data_dir" => self.data_dir = PathBuf::from(text(value)),
            "universe" => self.universe = number(value)?,
            "width" => self.width = number(value)?,
            "height" => self.height = number(value)?,
            "priority" => self.priority = number(value)?,
            "fps" => self.fps = number(value)?,
            "http_port" => self.http_port = number(value)?,
            "fit" => {
                let text = text(value);
                self.fit = Fit::parse(text.trim()).ok_or(format!("{text}: fit, fill or stretch"))?;
            }
            _ => return Err(format!("unknown option {name}")),
        }
        Ok(())
    }

    pub fn check(&self) -> Result<(), String> {
        if self.width == 0 || self.height == 0 || self.fps == 0 || self.universe == 0 || self.http_port == 0 {
            return Err("width, height, fps, universe and http_port must be above 0".into());
        }
        if self.name.is_empty() {
            return Err("the name cannot be empty".into());
        }
        if self.priority > MAX_PRIORITY {
            return Err(format!("priority must be 0 to {MAX_PRIORITY}"));
        }
        let last = self.universe as usize + universe_count(self.lights()) - 1;
        if last > MAX_UNIVERSE as usize {
            return Err(format!(
                "{}: universes {} to {last}, beyond {MAX_UNIVERSE} (E1.31's last): a lower universe",
                self.name, self.universe
            ));
        }
        Ok(())
    }

    pub fn lights(&self) -> usize {
        (self.width * self.height) as usize
    }
}

fn text(value: &Value) -> String {
    match value {
        Value::String(s) => s.clone(),
        other => other.to_string(),
    }
}

fn number<T: std::str::FromStr>(value: &Value) -> Result<T, String> {
    let text = text(value);
    text.trim().parse().map_err(|_| format!("not a valid number: {text}"))
}

/// A target "host[:port]", the port defaulting to the E1.31 port.
pub fn split_target(target: &str) -> (String, u16) {
    match target.rsplit_once(':') {
        Some((host, port)) => (host.to_string(), port.parse().unwrap_or(E131_PORT)),
        None => (target.to_string(), E131_PORT),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn options_then_environment() {
        let dir = std::env::temp_dir().join(format!("zilloscope-cast-config-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("options.json");
        std::fs::write(&file, r#"{"name": " Salon ", "target": "relay.local", "priority": 120, "fps": ""}"#).unwrap();
        let config = Config::load(&file, |name| (name == "ZS_CAST_PRIORITY").then(|| "180".into())).unwrap();
        assert_eq!(config.fit, Fit::Contain);
        let fill = Config::load(&file, |name| (name == "ZS_CAST_FIT").then(|| "fill".into())).unwrap();
        assert_eq!(fill.fit, Fit::Fill);
        assert!(Config::load(&file, |name| (name == "ZS_CAST_FIT").then(|| "zoom".into())).is_err());
        assert_eq!((config.name.as_str(), config.target.as_str()), ("Salon", "relay.local"));
        assert_eq!((config.priority, config.fps, config.lights(), config.http_port), (180, 30, 192 * 64, 8772));
        assert!(Config::load(&file, |name| (name == "ZS_CAST_PRIORITY").then(|| "201".into())).is_err());
        assert!(Config::load(&dir, |_| None).is_err(), "a directory is not an options file");
        assert_eq!(Config::load(&dir.join("none.json"), |_| None).unwrap().priority, 150);
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn one_renderer_per_display() {
        let dir = std::env::temp_dir().join(format!("zilloscope-cast-displays-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("options.json");
        std::fs::write(&file, r#"{"displays": [
            {"name": "Megazillo", "target": "10.0.0.5", "width": 192, "height": 64, "universe": 1},
            {"name": "Zillominee", "target": "zillominee.local", "width": 35, "height": 25, "universe": 101,
             "device_universe": 1, "fit": "fill", "priority": 120},
            {"name": "Off", "universe": 200, "cast": false}],
            "listen_port": 5570, "fps": 25, "http_port": 9000, "data_dir": "/tmp/zs"}"#).unwrap();
        assert_eq!(renderers(&file).unwrap(), Some(vec![0, 1]));
        assert!(Config::load(&file, |_| None).is_err(), "several displays need ZS_CAST_DISPLAY");
        let mini = Config::load(&file, |name| (name == "ZS_CAST_DISPLAY").then(|| "1".into())).unwrap();
        assert_eq!((mini.name.as_str(), mini.target.as_str()), ("Zillominee", "127.0.0.1:5570"));
        assert_eq!((mini.universe, mini.lights(), mini.fps, mini.priority, mini.fit), (101, 35 * 25, 25, 120, Fit::Fill));
        assert_eq!((mini.http_port, mini.data_dir.clone()), (9001, PathBuf::from("/tmp/zs/zillominee")));
        let mega = Config::load(&file, |name| (name == "ZS_CAST_DISPLAY").then(|| "0".into())).unwrap();
        assert_eq!((mega.http_port, mega.priority, mega.fit), (9000, 150, Fit::Contain));
        std::fs::remove_dir_all(&dir).unwrap();
        assert_eq!(renderers(&dir.join("none.json")).unwrap(), None);
    }

    #[test]
    fn universes_and_ports_within_bounds() {
        let dir = std::env::temp_dir().join(format!("zilloscope-cast-bounds-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("options.json");
        let load = |options: &str, index: &str| {
            std::fs::write(&file, options).unwrap();
            let index = index.to_string();
            Config::load(&file, move |name| (name == "ZS_CAST_DISPLAY").then(|| index.clone()))
        };
        // Megazillo needs 73 universes: from 63927 it ends on 63999, from 63990 beyond
        let mega = |universe: u32| format!(r#"{{"displays": [{{"name": "M", "width": 192, "height": 64, "universe": {universe}}}]}}"#);
        assert!(load(&mega(63927), "0").is_ok());
        assert!(load(&mega(63990), "0").unwrap_err().contains("beyond 63999"));
        // A second renderer on http_port + 1 = ws_port
        let two = r#"{"displays": [{"name": "A", "universe": 1}, {"name": "B", "universe": 200}],
                      "http_port": 8770, "ws_port": 8771}"#;
        assert!(load(two, "0").is_ok());
        assert!(load(two, "1").unwrap_err().contains("is the relay's"));
        let default_ws = r#"{"displays": [{"name": "A", "universe": 1}, {"name": "B", "universe": 200}], "http_port": 8770}"#;
        assert!(load(default_ws, "1").is_err(), "ws_port 8771 by default");
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn targets_default_to_the_e131_port() {
        assert_eq!(split_target("relay.local"), ("relay.local".into(), 5568));
        assert_eq!(split_target("10.0.0.5:15568"), ("10.0.0.5".into(), 15568));
    }
}
