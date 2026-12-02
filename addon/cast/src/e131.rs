//! E1.31 (sACN) data packets, ANSI E1.31-2025 Table 4-1, as the display reads them (index = y * width + x, 170 RGB
//! lights per universe from the first universe, as the device's own receiver and ESPHome's `e131` effect).

pub const E131_PORT: u16 = 5568;
pub const LIGHTS_PER_UNIVERSE: usize = 170;
pub const CID_SIZE: usize = 16;
pub const SOURCE_NAME_SIZE: usize = 64;
/// Framing layer option (6.2.6): the source stops; receivers drop it at once.
pub const OPTION_STREAM_TERMINATED: u8 = 0x40;
pub const MAX_PRIORITY: u8 = 200;

const VALUES_AT: usize = 126;
const ACN_PACKET_IDENTIFIER: &[u8; 12] = b"ASC-E1.17\0\0\0";
const VECTOR_ROOT_E131_DATA: u32 = 0x0000_0004;
const VECTOR_E131_DATA_PACKET: u32 = 0x0000_0002;
const VECTOR_DMP_SET_PROPERTY: u8 = 0x02;

/// What stays the same in every packet of a source.
pub struct Source {
    pub cid: [u8; CID_SIZE],
    pub name: String,
    pub priority: u8,
}

/// Universes needed for `lights` lights.
pub fn universe_count(lights: usize) -> usize {
    lights.div_ceil(LIGHTS_PER_UNIVERSE)
}

/// The part of `rgb` (3 bytes per light) that universe `index` (0 for the first) carries.
pub fn universe_values(rgb: &[u8], index: usize) -> &[u8] {
    let start = (index * LIGHTS_PER_UNIVERSE * 3).min(rgb.len());
    let end = (start + LIGHTS_PER_UNIVERSE * 3).min(rgb.len());
    &rgb[start..end]
}

/// Writes into `out` the data packet of `universe` carrying `values` (at most 512).
pub fn data_packet(out: &mut Vec<u8>, source: &Source, universe: u16, sequence: u8, options: u8, values: &[u8]) {
    let values = &values[..values.len().min(512)];
    let length = VALUES_AT + values.len();
    out.clear();
    out.resize(length, 0);
    let p = out.as_mut_slice();
    // Root layer
    p[0..2].copy_from_slice(&0x0010u16.to_be_bytes()); // preamble size
    p[4..16].copy_from_slice(ACN_PACKET_IDENTIFIER);
    p[16..18].copy_from_slice(&flags_and_length(length - 16));
    p[18..22].copy_from_slice(&VECTOR_ROOT_E131_DATA.to_be_bytes());
    p[22..38].copy_from_slice(&source.cid);
    // Framing layer
    p[38..40].copy_from_slice(&flags_and_length(length - 38));
    p[40..44].copy_from_slice(&VECTOR_E131_DATA_PACKET.to_be_bytes());
    let name = truncate_utf8(&source.name, SOURCE_NAME_SIZE - 1);
    p[44..44 + name.len()].copy_from_slice(name.as_bytes());
    p[108] = source.priority.min(MAX_PRIORITY);
    // 109-110: synchronization address 0, no synchronization
    p[111] = sequence;
    p[112] = options;
    p[113..115].copy_from_slice(&universe.to_be_bytes());
    // DMP layer
    p[115..117].copy_from_slice(&flags_and_length(length - 115));
    p[117] = VECTOR_DMP_SET_PROPERTY;
    p[118] = 0xa1; // address type and data type
    // 119-120: first property address 0
    p[121..123].copy_from_slice(&1u16.to_be_bytes()); // address increment
    p[123..125].copy_from_slice(&(values.len() as u16 + 1).to_be_bytes()); // property value count
    // 125: start code 0
    p[VALUES_AT..].copy_from_slice(values);
}

fn flags_and_length(length: usize) -> [u8; 2] {
    (0x7000 | (length as u16 & 0x0fff)).to_be_bytes()
}

/// The longest prefix of `text` of at most `max` bytes that ends on a character boundary.
fn truncate_utf8(text: &str, max: usize) -> &str {
    let mut end = text.len().min(max);
    while !text.is_char_boundary(end) {
        end -= 1;
    }
    &text[..end]
}

#[cfg(test)]
mod tests {
    use super::*;

    fn hex(text: &str) -> Vec<u8> {
        (0..text.len()).step_by(2).map(|i| u8::from_str_radix(&text[i..i + 2], 16).unwrap()).collect()
    }

    /// The packets of tests/e131-packets/packets.txt, the other writers' and the readers' too: byte for byte.
    #[test]
    fn shared_packets() {
        let text = include_str!("../../../tests/e131-packets/packets.txt");
        let lines: Vec<&str> = text.lines().filter(|line| !line.is_empty() && !line.starts_with('#')).collect();
        assert_eq!(lines.len(), 4);
        for line in lines {
            let f: Vec<&str> = line.split_whitespace().collect();
            let source = Source {
                cid: hex(f[5]).try_into().unwrap(),
                name: String::from_utf8(hex(f[6])).unwrap(),
                priority: f[4].parse().unwrap(),
            };
            let values: Vec<u8> = (0..f[8].parse::<usize>().unwrap()).map(|i| i as u8).collect();
            let mut out = Vec::new();
            let options = u8::from_str_radix(f[3], 16).unwrap();
            data_packet(&mut out, &source, f[1].parse().unwrap(), f[2].parse().unwrap(), options, &values);
            assert_eq!(out, hex(f[9]), "{}", f[0]);
        }
    }

    fn source() -> Source {
        let mut cid = [0u8; CID_SIZE];
        cid[0] = 0xab;
        cid[15] = 0x42;
        Source { cid, name: "Zilloscope cast".into(), priority: 150 }
    }

    #[test]
    fn a_full_universe_follows_table_4_1() {
        let mut p = Vec::new();
        data_packet(&mut p, &source(), 0x0102, 7, 0, &[9; 510]);
        assert_eq!(p.len(), 636);
        assert_eq!(&p[0..4], &[0x00, 0x10, 0x00, 0x00]);
        assert_eq!(&p[4..16], b"ASC-E1.17\0\0\0");
        assert_eq!(&p[16..18], &[0x72, 0x6c]); // 636 - 16 = 620
        assert_eq!(&p[18..22], &[0, 0, 0, 4]);
        assert_eq!((p[22], p[37]), (0xab, 0x42));
        assert_eq!(&p[38..40], &[0x72, 0x56]); // 636 - 38 = 598
        assert_eq!(&p[40..44], &[0, 0, 0, 2]);
        assert_eq!(&p[44..59], b"Zilloscope cast");
        assert_eq!(p[59], 0);
        assert_eq!((p[108], p[109], p[110], p[111], p[112]), (150, 0, 0, 7, 0));
        assert_eq!(&p[113..115], &[0x01, 0x02]);
        assert_eq!(&p[115..117], &[0x72, 0x09]); // 636 - 115 = 521
        assert_eq!(&p[117..125], &[0x02, 0xa1, 0, 0, 0, 1, 0x01, 0xff]); // count 511 = 510 values + start code
        assert_eq!(p[125], 0);
        assert!(p[126..].iter().all(|&v| v == 9));
    }

    #[test]
    fn the_last_universe_is_shorter() {
        let rgb: Vec<u8> = (0..192 * 64 * 3).map(|i| i as u8).collect();
        assert_eq!(universe_count(192 * 64), 73);
        assert_eq!(universe_values(&rgb, 0).len(), 510);
        assert_eq!(universe_values(&rgb, 72).len(), (192 * 64 - 72 * 170) * 3);
        assert_eq!(universe_values(&rgb, 1)[0], (170 * 3) as u8);
        let mut p = Vec::new();
        data_packet(&mut p, &source(), 73, 0, OPTION_STREAM_TERMINATED, universe_values(&rgb, 72));
        assert_eq!(p.len(), 126 + 144);
        assert_eq!(&p[123..125], &[0, 145]);
        assert_eq!(p[112], OPTION_STREAM_TERMINATED);
    }

    #[test]
    fn long_names_and_priorities_are_clamped() {
        let mut s = source();
        s.name = "é".repeat(40); // 80 bytes
        s.priority = 255;
        let mut p = Vec::new();
        data_packet(&mut p, &s, 1, 0, 0, &[]);
        let name = &p[44..108];
        let used = name.iter().position(|&b| b == 0).unwrap();
        assert_eq!(used, 62); // 31 characters of 2 bytes, then at least one 0
        assert_eq!(p[108], MAX_PRIORITY);
    }
}
