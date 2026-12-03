//! One line per event, prefixed with the UTC time (ISO 8601, milliseconds), as the TypeScript relay did. URLs are
//! written without their query: Home Assistant signs its media URLs there (authSig, valid for a day). The control
//! characters of a line (a source name or a title sent by the network, with a line feed) are written as escapes: a
//! line of the log is one event, never a forged one.

use std::time::{SystemTime, UNIX_EPOCH};

/// Lines start with "[tag] " after the time when ZS_LOG_TAG is set (the add-on runs two programs into one log).
pub fn log(line: &str) {
    let tag = std::env::var("ZS_LOG_TAG").map(|t| format!("[{t}] ")).unwrap_or_default();
    println!("{} {tag}{}", timestamp(SystemTime::now()), printable(&without_queries(line)));
}

/// `text` with its control characters (line feeds, escapes of the terminal...) written as \n, \u{1b}...
pub fn printable(text: &str) -> String {
    if !text.chars().any(char::is_control) {
        return text.to_string();
    }
    text.chars().map(|c| if c.is_control() { c.escape_default().to_string() } else { c.to_string() }).collect()
}

/// `text` with the query of every http(s) URL replaced by "?…" (a URL ends at a space; the punctuation that ends it,
/// such as the ':' of "url: error", stays).
fn without_queries(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    let mut rest = text;
    while let Some(at) = [rest.find("http://"), rest.find("https://")].into_iter().flatten().min() {
        let end = rest[at..].find(char::is_whitespace).map_or(rest.len(), |e| at + e);
        let word = &rest[at..end];
        out.push_str(&rest[..at]);
        match word.split_once('?') {
            Some((base, query)) => {
                let kept = query.len() - query.trim_end_matches([':', ',', ';', ')']).len();
                out.push_str(base);
                out.push_str("?…");
                out.push_str(&query[query.len() - kept..]);
            }
            None => out.push_str(word),
        }
        rest = &rest[end..];
    }
    out.push_str(rest);
    out
}

fn timestamp(time: SystemTime) -> String {
    let since = time.duration_since(UNIX_EPOCH).unwrap_or_default();
    let seconds = since.as_secs();
    let (days, rest) = ((seconds / 86_400) as i64, seconds % 86_400);
    let (year, month, day) = civil_from_days(days);
    format!(
        "{year:04}-{month:02}-{day:02}T{:02}:{:02}:{:02}.{:03}Z",
        rest / 3600,
        rest / 60 % 60,
        rest % 60,
        since.subsec_millis()
    )
}

/// Days since 1970-01-01 to (year, month, day), proleptic Gregorian calendar (H. Hinnant's algorithm).
fn civil_from_days(days: i64) -> (i64, u32, u32) {
    let z = days + 719_468;
    let era = z.div_euclid(146_097);
    let doe = z.rem_euclid(146_097);
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let day = (doy - (153 * mp + 2) / 5 + 1) as u32;
    let month = if mp < 10 { mp + 3 } else { mp - 9 } as u32;
    (yoe + era * 400 + i64::from(month <= 2), month, day)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::Duration;

    #[test]
    fn control_characters_are_escaped() {
        assert_eq!(printable("source\nfake line\r\u{1b}[31m"), "source\\nfake line\\r\\u{1b}[31m");
        assert_eq!(printable("Zillominée ok"), "Zillominée ok");
    }

    #[test]
    fn signed_urls_lose_their_query() {
        let line =
            "media http://ha:8123/media/a%20b.mkv?authSig=eyJ.x.y (Film), https://x/y?t=1: refused, http://plain/z";
        let clean = "media http://ha:8123/media/a%20b.mkv?… (Film), https://x/y?…: refused, http://plain/z";
        assert_eq!(without_queries(line), clean);
        assert_eq!(without_queries("no url here"), "no url here");
    }

    #[test]
    fn iso_timestamps() {
        assert_eq!(timestamp(UNIX_EPOCH), "1970-01-01T00:00:00.000Z");
        assert_eq!(timestamp(UNIX_EPOCH + Duration::from_millis(1_795_626_309_250)), "2026-11-25T17:05:09.250Z");
        assert_eq!(timestamp(UNIX_EPOCH + Duration::from_secs(951_782_400)), "2000-02-29T00:00:00.000Z");
    }
}
