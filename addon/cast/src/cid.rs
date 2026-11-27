//! The component identifier (CID) of the service: a random UUID drawn at the first start and kept in the data folder,
//! so that receivers and the relay see the same source across restarts (E1.31 5.6, 6.2.3.3: the CID orders sources of
//! equal priority).

use std::io::{self, Read};
use std::path::Path;

use crate::e131::CID_SIZE;

/// The CID kept in `file`, or a new one written there.
pub fn load_or_create(file: &Path) -> io::Result<[u8; CID_SIZE]> {
    if let Ok(text) = std::fs::read_to_string(file)
        && let Some(cid) = parse(text.trim())
    {
        return Ok(cid);
    }
    let cid = random_uuid()?;
    if let Some(dir) = file.parent() {
        std::fs::create_dir_all(dir)?;
    }
    std::fs::write(file, format!("{}\n", format(&cid)))?;
    Ok(cid)
}

/// A random UUID (version 4).
pub fn random_uuid() -> io::Result<[u8; CID_SIZE]> {
    let mut uuid = [0u8; CID_SIZE];
    std::fs::File::open("/dev/urandom")?.read_exact(&mut uuid)?;
    uuid[6] = (uuid[6] & 0x0f) | 0x40; // version 4, random
    uuid[8] = (uuid[8] & 0x3f) | 0x80; // RFC 4122 variant
    Ok(uuid)
}

/// A random UUID, or one from the clock if /dev/urandom cannot be read (for identifiers that only need to differ).
pub fn random() -> [u8; CID_SIZE] {
    random_uuid().unwrap_or_else(|_| {
        let nanos = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap_or_default().as_nanos();
        nanos.to_le_bytes()
    })
}

/// 8-4-4-4-12 lowercase hexadecimal.
pub fn format(cid: &[u8; CID_SIZE]) -> String {
    let hex: String = cid.iter().map(|b| format!("{b:02x}")).collect();
    format!("{}-{}-{}-{}-{}", &hex[0..8], &hex[8..12], &hex[12..16], &hex[16..20], &hex[20..32])
}

/// A UUID, with or without dashes.
pub fn parse(text: &str) -> Option<[u8; CID_SIZE]> {
    let hex: String = text.chars().filter(|c| *c != '-').collect();
    if hex.len() != 2 * CID_SIZE || !hex.is_ascii() {
        return None;
    }
    let mut cid = [0u8; CID_SIZE];
    for (i, byte) in cid.iter_mut().enumerate() {
        *byte = u8::from_str_radix(&hex[2 * i..2 * i + 2], 16).ok()?;
    }
    Some(cid)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn drawn_once_then_kept() {
        let dir = std::env::temp_dir().join(format!("zilloscope-cast-cid-{}", std::process::id()));
        let file = dir.join("sub/cid");
        let first = load_or_create(&file).unwrap();
        assert_eq!((first[6] >> 4, first[8] >> 6), (4, 2));
        assert_eq!(load_or_create(&file).unwrap(), first);
        assert_eq!(parse(&std::fs::read_to_string(&file).unwrap().trim().replace('-', "")), Some(first));
        std::fs::write(&file, "not a uuid").unwrap();
        assert_ne!(load_or_create(&file).unwrap(), first, "an unreadable CID is replaced");
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn text_form() {
        let cid = parse("f361f027-6c6f-4b99-97c5-5150ae477075").unwrap();
        assert_eq!(format(&cid), "f361f027-6c6f-4b99-97c5-5150ae477075");
        assert!(parse("f361f027").is_none());
        assert!(parse("zz61f0276c6f4b9997c55150ae477075").is_none());
    }
}
