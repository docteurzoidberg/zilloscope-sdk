//! The values of the add-on's options (/data/options.json, written by the Supervisor), read the same way by the relay
//! and the cast: an empty or null value is left out, a number may come as text, a file that exists but cannot be
//! read is an error (not a silent fallback to the defaults).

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
    fn options_files() {
        assert!(read(Path::new("/nonexistent/options.json")).unwrap().is_empty());
        assert!(read(Path::new("/")).is_err(), "a directory is not an options file");
    }
}
