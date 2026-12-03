//! E1.31 (sACN) data packets, ANSI E1.31-2025 Table 4-1, written by the cast and read by the relay, as the display
//! reads them (components/zilloscope/e131.cpp: ESPHome's e131 component, with the length checks of
//! esphome/esphome#23329): 170 RGB lights per universe from the first universe, light index = y * width + x.
//! tests/e131-packets/packets.txt holds the bytes every writer and reader of the repository agrees on.

pub const E131_PORT: u16 = 5568;
pub const LIGHTS_PER_UNIVERSE: usize = 170;
pub const CID_SIZE: usize = 16;
pub const SOURCE_NAME_SIZE: usize = 64;
/// Framing layer options (ANSI E1.31-2025, 6.2.6).
pub const OPTION_PREVIEW_DATA: u8 = 0x80;
/// The source stops; receivers drop it at once.
pub const OPTION_STREAM_TERMINATED: u8 = 0x40;
/// The highest priority of the standard.
pub const MAX_PRIORITY: u8 = 200;

const ACN_PACKET_IDENTIFIER: &[u8; 12] = b"ASC-E1.17\0\0\0";
const VECTOR_ROOT_E131_DATA: u32 = 0x0000_0004;
const VECTOR_E131_DATA_PACKET: u32 = 0x0000_0002;
const VECTOR_DMP_SET_PROPERTY: u8 = 0x02;
const START_CODE_AT: usize = 125; // DMX start code, then the values
const VALUES_AT: usize = 126;
const MAX_VALUES: usize = 513; // start code included

/* ---- writing (the cast) */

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

/// Writes into `out` the data packet of `universe` carrying `values` (at most 512), its priority at most
/// MAX_PRIORITY.
pub fn data_packet(out: &mut Vec<u8>, source: &Source, universe: u16, sequence: u8, options: u8, values: &[u8]) {
    let priority = source.priority.min(MAX_PRIORITY);
    write_packet(out, &source.cid, &source.name, priority, universe, sequence, options, values);
}

/// The same with any priority, beyond the standard's too: the tests send what a foreign source could.
#[allow(clippy::too_many_arguments)]
pub fn write_packet(
    out: &mut Vec<u8>,
    cid: &[u8; CID_SIZE],
    name: &str,
    priority: u8,
    universe: u16,
    sequence: u8,
    options: u8,
    values: &[u8],
) {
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
    p[22..38].copy_from_slice(cid);
    // Framing layer
    p[38..40].copy_from_slice(&flags_and_length(length - 38));
    p[40..44].copy_from_slice(&VECTOR_E131_DATA_PACKET.to_be_bytes());
    let name = truncate_utf8(name, SOURCE_NAME_SIZE - 1);
    p[44..44 + name.len()].copy_from_slice(name.as_bytes());
    p[108] = priority;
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

/* ---- reading (the relay) */

#[derive(Debug)]
pub struct E131Data<'a> {
    pub universe: u16,
    /// DMX values, start code excluded.
    pub values: &'a [u8],
    /// Source name of the sender, as the packet carries it (its bytes up to the first 0): read as text only when
    /// shown, not for every packet.
    pub source: &'a [u8],
    /// The sender's identity.
    pub cid: [u8; CID_SIZE],
    pub priority: u8,
    pub sequence: u8,
    pub options: u8,
}

fn be16(p: &[u8], at: usize) -> u16 {
    u16::from_be_bytes([p[at], p[at + 1]])
}
fn be32(p: &[u8], at: usize) -> u32 {
    u32::from_be_bytes([p[at], p[at + 1], p[at + 2], p[at + 3]])
}

/// A UDP payload; None if it is not an E1.31 data packet, or announces no value or more values than it carries.
pub fn parse(packet: &[u8]) -> Option<E131Data<'_>> {
    if packet.len() < START_CODE_AT + 2 || &packet[4..16] != ACN_PACKET_IDENTIFIER {
        return None;
    }
    if be32(packet, 18) != 4 || be32(packet, 40) != 2 || packet[117] != 2 || packet[START_CODE_AT] != 0 {
        return None;
    }
    let count = be16(packet, 123) as usize;
    if !(1..=MAX_VALUES).contains(&count) || START_CODE_AT + count > packet.len() {
        return None;
    }
    let name = &packet[44..108];
    let name = &name[..name.iter().position(|&b| b == 0).unwrap_or(name.len())];
    Some(E131Data {
        universe: be16(packet, 113),
        values: &packet[VALUES_AT..START_CODE_AT + count],
        source: name,
        cid: packet[22..22 + CID_SIZE].try_into().unwrap(),
        priority: packet[108],
        sequence: packet[111],
        options: packet[112],
    })
}

impl E131Data<'_> {
    /// The source's name as text (a byte that is not UTF-8 shown as U+FFFD).
    pub fn name(&self) -> std::borrow::Cow<'_, str> {
        String::from_utf8_lossy(self.source)
    }
}

/// Renumbers an E1.31 data packet (its framing layer's universe).
pub fn set_universe(packet: &mut [u8], universe: u16) {
    packet[113..115].copy_from_slice(&universe.to_be_bytes());
}

/// Copies the lights of `data` into `rgb` (3 bytes per light); with `blank_rest`, the lights of the universe that
/// `data` does not carry turn black (a source taking over must not leave the previous one's colours). False if the
/// universe is not ours.
pub fn apply(data: &E131Data, first_universe: u16, rgb: &mut [u8], blank_rest: bool) -> bool {
    let lights = rgb.len() / 3;
    let last = first_universe as usize + universe_count(lights) - 1;
    let universe = data.universe as usize;
    if universe < first_universe as usize || universe > last {
        return false;
    }
    let offset = (universe - first_universe as usize) * LIGHTS_PER_UNIVERSE;
    let universe_end = lights.min(offset + LIGHTS_PER_UNIVERSE);
    let end = universe_end.min(offset + data.values.len() / 3).max(offset);
    rgb[offset * 3..end * 3].copy_from_slice(&data.values[..(end - offset) * 3]);
    if blank_rest {
        rgb[end * 3..universe_end * 3].fill(0);
    }
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    fn hex(text: &str) -> Vec<u8> {
        (0..text.len()).step_by(2).map(|i| u8::from_str_radix(&text[i..i + 2], 16).unwrap()).collect()
    }

    /// An E1.31 data packet of universe `universe`, as a foreign source sends it; `count` overrides the count of
    /// values it announces (a packet that lies).
    fn packet(universe: u16, values: &[u8], sequence: u8, count: Option<u16>) -> Vec<u8> {
        let mut p = Vec::new();
        write_packet(&mut p, &[0; CID_SIZE], "megazillo-test", 100, universe, sequence, 0, values);
        if let Some(count) = count {
            p[123..125].copy_from_slice(&count.to_be_bytes());
        }
        p
    }

    fn source() -> Source {
        let mut cid = [0u8; CID_SIZE];
        cid[0] = 0xab;
        cid[15] = 0x42;
        Source { cid, name: "Zilloscope cast".into(), priority: 150 }
    }

    /// tests/e131-packets/packets.txt, shared with the display, the simulator and pixel-cast: the cast writes those
    /// bytes, and the relay reads back what they carry.
    #[test]
    fn shared_packets() {
        let text = include_str!("../../../tests/e131-packets/packets.txt");
        let lines: Vec<&str> = text.lines().filter(|line| !line.is_empty() && !line.starts_with('#')).collect();
        assert_eq!(lines.len(), 4);
        for line in lines {
            let f: Vec<&str> = line.split_whitespace().collect();
            let (universe, sequence, priority) = (f[1].parse().unwrap(), f[2].parse().unwrap(), f[4].parse().unwrap());
            let options = u8::from_str_radix(f[3], 16).unwrap();
            let name = String::from_utf8(hex(f[6])).unwrap();
            let source = Source { cid: hex(f[5]).try_into().unwrap(), name, priority };
            let values: Vec<u8> = (0..f[8].parse::<usize>().unwrap()).map(|i| i as u8).collect();
            let bytes = hex(f[9]);
            let mut written = Vec::new();
            data_packet(&mut written, &source, universe, sequence, options, &values);
            assert_eq!(written, bytes, "{}: written", f[0]);
            let data = parse(&bytes).unwrap_or_else(|| panic!("{}: refused", f[0]));
            let read = (data.universe, data.sequence, data.options, data.priority);
            assert_eq!(read, (universe, sequence, options, priority), "{}", f[0]);
            assert_eq!((data.cid, data.values), (source.cid, &values[..]), "{}", f[0]);
            assert_eq!(data.source, hex(f[7]), "{}: the name sent", f[0]);
        }
    }

    /// What the cast writes, the relay reads: every universe of a frame, each length of the last one.
    #[test]
    fn the_relay_reads_what_the_cast_writes() {
        for lights in [1, 169, 170, 171, 35 * 25, 192 * 64] {
            let rgb: Vec<u8> = (0..lights * 3).map(|i| (i * 7) as u8).collect();
            let mut frame = vec![0u8; lights * 3];
            let mut p = Vec::new();
            for index in 0..universe_count(lights) {
                data_packet(&mut p, &source(), 101 + index as u16, index as u8, 0, universe_values(&rgb, index));
                let data = parse(&p).expect("read back");
                assert_eq!((data.priority, data.cid, data.source), (150, source().cid, &b"Zilloscope cast"[..]));
                assert!(apply(&data, 101, &mut frame, true));
            }
            assert_eq!(frame, rgb, "{lights} lights");
        }
    }

    #[test]
    fn a_frame_needs_73_universes() {
        assert_eq!(universe_count(192 * 64), 73);
    }

    #[test]
    fn a_packet_is_parsed_and_placed_at_its_universe() {
        let mut frame = vec![0u8; 192 * 64 * 3];
        let values: Vec<u8> = (0..510).map(|i| (i & 255) as u8).collect();
        let p = packet(3, &values, 0, None);
        let data = parse(&p).unwrap();
        assert_eq!(data.universe, 3);
        assert_eq!(data.name(), "megazillo-test");
        assert!(apply(&data, 1, &mut frame, false));
        let at = 2 * LIGHTS_PER_UNIVERSE * 3;
        assert_eq!(&frame[at..at + 510], &values[..]);
        assert_eq!(frame[at - 1], 0);
        assert_eq!(frame[at + 510], 0);
    }

    #[test]
    fn foreign_universes_bad_identifiers_and_start_codes_are_refused() {
        let mut frame = vec![0u8; 192 * 64 * 3];
        let p = packet(74, &[0; 510], 0, None);
        assert!(!apply(&parse(&p).unwrap(), 1, &mut frame, false));
        let mut bad = p.clone();
        bad[4] = 0x42;
        assert!(parse(&bad).is_none());
        let mut start_code = packet(1, &[0; 510], 0, None);
        start_code[125] = 0xdd;
        assert!(parse(&start_code).is_none());
    }

    #[test]
    fn the_last_universe_stays_in_bounds_and_lying_packets_are_rejected() {
        let mut frame = vec![0u8; 192 * 64 * 3];
        let p = packet(73, &[7; 510], 0, None);
        assert!(apply(&parse(&p).unwrap(), 1, &mut frame, false));
        assert_eq!(frame[frame.len() - 1], 7); // 12288 - 72 * 170 = 48 lights in universe 73
        assert!(parse(&packet(2, &[9; 30], 0, Some(513))).is_none()); // count says 512 values, 30 sent
        assert!(parse(&packet(2, &[9; 30], 0, Some(0))).is_none());
    }

    #[test]
    fn the_framing_layer_is_read() {
        let mut cid = [0u8; CID_SIZE];
        cid[15] = 0x2a;
        let mut p = Vec::new();
        write_packet(&mut p, &cid, "megazillo-test", 150, 7, 9, OPTION_STREAM_TERMINATED, &[1, 2, 3]);
        let data = parse(&p).unwrap();
        assert_eq!((data.cid, data.priority, data.sequence, data.options), (cid, 150, 9, OPTION_STREAM_TERMINATED));
    }

    #[test]
    fn a_takeover_blanks_the_rest_of_its_universe_only() {
        let mut frame = vec![0x55u8; 192 * 64 * 3];
        let p = packet(2, &[10, 20, 30, 40, 50, 60, 70], 0, None); // 2 lights and a stray value
        let data = parse(&p).unwrap();
        assert!(apply(&data, 1, &mut frame, false));
        assert_eq!((frame[170 * 3], frame[171 * 3 + 2], frame[172 * 3]), (10, 60, 0x55));
        assert!(apply(&data, 1, &mut frame, true));
        assert_eq!((frame[172 * 3], frame[339 * 3 + 2]), (0, 0));
        assert_eq!((frame[340 * 3], frame[169 * 3]), (0x55, 0x55));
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

    /// 100 000 packets made from a valid one by random changes (bytes, lengths, counts): parse never panics, and
    /// what it accepts stays within the packet.
    #[test]
    fn random_packets_never_crash_the_reader() {
        let mut seed: u64 = 0x2545_f491_4f6c_dd1d;
        let mut random = move || {
            seed ^= seed << 13;
            seed ^= seed >> 7;
            seed ^= seed << 17;
            seed
        };
        let mut valid = Vec::new();
        data_packet(&mut valid, &source(), 1, 0, 0, &[7; 510]);
        let mut accepted = 0;
        for _ in 0..100_000 {
            let mut p = valid[..(random() as usize % (valid.len() + 1))].to_vec();
            for _ in 0..random() % 6 {
                if !p.is_empty() {
                    let at = random() as usize % p.len();
                    p[at] = random() as u8;
                }
            }
            if random() % 4 == 0 && p.len() > 125 {
                p[123..125].copy_from_slice(&((random() % 1024) as u16).to_be_bytes()); // a lying count
            }
            if let Some(data) = parse(&p) {
                accepted += 1;
                assert!(data.values.len() <= 512 && data.source.len() <= SOURCE_NAME_SIZE);
                let mut frame = vec![0u8; 192 * 64 * 3];
                apply(&data, 1, &mut frame, true);
            }
        }
        assert!(accepted > 1000, "some changes keep a valid packet: {accepted}");
    }
}
