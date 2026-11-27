//! Relay settings: defaults, then /data/options.json (Home Assistant add-on options), then MZ_RELAY_<NAME>
//! environment variables. Same names and conversions as the TypeScript relay it replaces.

use std::path::Path;

use serde_json::Value;

use crate::e131::E131_PORT;

#[derive(Clone, Debug, PartialEq)]
pub struct Config {
    pub width: u32,
    pub height: u32,
    /// First universe, as the device's `e131_universe`.
    pub universe: u16,
    /// E1.31 in.
    pub listen_port: u16,
    /// Also join the multicast group of each universe.
    pub multicast: bool,
    /// "host[:port]": where the packets go on (the device).
    pub targets: Vec<String>,
    /// WebSocket and status.
    pub ws_port: u16,
    /// Frames sent to the cards, at most.
    pub max_fps: u32,
}

impl Default for Config {
    fn default() -> Self {
        Self {
            width: 192,
            height: 64,
            universe: 1,
            listen_port: E131_PORT,
            multicast: false,
            targets: Vec::new(),
            ws_port: 8771,
            max_fps: 30,
        }
    }
}

const NAMES: [&str; 8] = [
    "width",
    "height",
    "universe",
    "listen_port",
    "multicast",
    "targets",
    "ws_port",
    "max_fps",
];

impl Config {
    /// Reads `options_file` (if present) and the environment, given as a lookup function for the tests.
    pub fn load(options_file: &Path, env: impl Fn(&str) -> Option<String>) -> Result<Self, String> {
        // No file: defaults and environment. A file that cannot be read is an error, not a silent fallback to the
        // defaults (the Supervisor writes it readable by root only).
        let options: serde_json::Map<String, Value> = match std::fs::read_to_string(options_file) {
            Ok(text) => serde_json::from_str(&text)
                .map_err(|error| format!("{}: {error}", options_file.display()))?,
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => serde_json::Map::new(),
            Err(error) => return Err(format!("{}: {error}", options_file.display())),
        };
        let mut config = Self::default();
        for name in NAMES {
            let value = match env(&format!("MZ_RELAY_{}", name.to_uppercase())) {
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
        if config.width == 0 || config.height == 0 || config.max_fps == 0 {
            return Err("width, height and max_fps must be above 0".into());
        }
        Ok(config)
    }

    fn set(&mut self, name: &str, value: &Value) -> Result<(), String> {
        match name {
            "targets" => {
                let items: Vec<String> = match value {
                    Value::Array(items) => items.iter().map(text).collect(),
                    other => text(other).split(',').map(str::to_string).collect(),
                };
                self.targets = items.into_iter().map(|t| t.trim().to_string()).filter(|t| !t.is_empty()).collect();
            }
            "multicast" => self.multicast = matches!(value, Value::Bool(true)) || matches!(text(value).as_str(), "true" | "1"),
            "width" => self.width = number(value)?,
            "height" => self.height = number(value)?,
            "universe" => self.universe = number(value)?,
            "listen_port" => self.listen_port = number(value)?,
            "ws_port" => self.ws_port = number(value)?,
            "max_fps" => self.max_fps = number(value)?,
            _ => unreachable!(),
        }
        Ok(())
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

    fn none(_: &str) -> Option<String> {
        None
    }

    #[test]
    fn defaults_without_options() {
        let config = Config::load(Path::new("/nonexistent/options.json"), none).unwrap();
        assert_eq!(config, Config::default());
    }

    #[test]
    fn options_then_environment() {
        let dir = std::env::temp_dir().join(format!("megazillo-relay-test-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("options.json");
        std::fs::write(&file, r#"{"targets": ["10.0.0.5", " dev.local:6000 "], "multicast": true, "max_fps": 20, "universe": ""}"#)
            .unwrap();
        let config = Config::load(&file, |name| match name {
            "MZ_RELAY_MAX_FPS" => Some("25".into()),
            _ => None,
        })
        .unwrap();
        assert_eq!(config.targets, vec!["10.0.0.5", "dev.local:6000"]);
        assert!(config.multicast);
        assert_eq!(config.max_fps, 25);
        assert_eq!(config.universe, 1);
        let config = Config::load(&file, |name| (name == "MZ_RELAY_TARGETS").then(|| "a, b:1234,".into())).unwrap();
        assert_eq!(config.targets, vec!["a", "b:1234"]);
        assert!(Config::load(&file, |name| (name == "MZ_RELAY_WS_PORT").then(|| "eighty".into())).is_err());
        assert!(Config::load(&dir, none).is_err(), "a directory is not an options file");
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn targets_default_to_the_e131_port() {
        assert_eq!(split_target("dev.local"), ("dev.local".into(), 5568));
        assert_eq!(split_target("10.0.0.5:6000"), ("10.0.0.5".into(), 6000));
    }
}
