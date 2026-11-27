//! Service settings: defaults, then /data/options.json (Home Assistant add-on options), then MZ_CAST_<NAME>
//! environment variables. Same rules as the relay's settings (relay/src/config.rs): an empty or null value is left
//! out, and an options file that exists but cannot be read is an error.

use std::path::{Path, PathBuf};

use serde_json::Value;

use crate::e131::{E131_PORT, MAX_PRIORITY};
use crate::player::Fit;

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
            name: "Megazillo".into(),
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
        Some(home) => PathBuf::from(home).join(".local/share/megazillo-cast"),
        None => PathBuf::from("."),
    }
}

const NAMES: [&str; 10] =
    ["name", "target", "universe", "width", "height", "priority", "fps", "fit", "data_dir", "http_port"];

impl Config {
    /// Reads `options_file` (if present) and the environment, given as a lookup function for the tests.
    pub fn load(options_file: &Path, env: impl Fn(&str) -> Option<String>) -> Result<Self, String> {
        let options: serde_json::Map<String, Value> = match std::fs::read_to_string(options_file) {
            Ok(text) => serde_json::from_str(&text).map_err(|error| format!("{}: {error}", options_file.display()))?,
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => serde_json::Map::new(),
            Err(error) => return Err(format!("{}: {error}", options_file.display())),
        };
        let mut config = Self::default();
        for name in NAMES {
            let value = match env(&format!("MZ_CAST_{}", name.to_uppercase())) {
                Some(text) => Value::String(text),
                None => match options.get(name) {
                    Some(value) => value.clone(),
                    None => continue,
                },
            };
            if value == Value::String(String::new()) || value.is_null() {
                continue;
            }
            config.set(name, &value).map_err(|error| format!("option {name}: {error}"))?;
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
        let dir = std::env::temp_dir().join(format!("megazillo-cast-config-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("options.json");
        std::fs::write(&file, r#"{"name": " Salon ", "target": "relay.local", "priority": 120, "fps": ""}"#).unwrap();
        let config = Config::load(&file, |name| (name == "MZ_CAST_PRIORITY").then(|| "180".into())).unwrap();
        assert_eq!(config.fit, Fit::Contain);
        let fill = Config::load(&file, |name| (name == "MZ_CAST_FIT").then(|| "fill".into())).unwrap();
        assert_eq!(fill.fit, Fit::Fill);
        assert!(Config::load(&file, |name| (name == "MZ_CAST_FIT").then(|| "zoom".into())).is_err());
        assert_eq!((config.name.as_str(), config.target.as_str()), ("Salon", "relay.local"));
        assert_eq!((config.priority, config.fps, config.lights(), config.http_port), (180, 30, 192 * 64, 8772));
        assert!(Config::load(&file, |name| (name == "MZ_CAST_PRIORITY").then(|| "201".into())).is_err());
        assert!(Config::load(&dir, |_| None).is_err(), "a directory is not an options file");
        assert_eq!(Config::load(&dir.join("none.json"), |_| None).unwrap().priority, 150);
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn targets_default_to_the_e131_port() {
        assert_eq!(split_target("relay.local"), ("relay.local".into(), 5568));
        assert_eq!(split_target("10.0.0.5:15568"), ("10.0.0.5".into(), 15568));
    }
}
