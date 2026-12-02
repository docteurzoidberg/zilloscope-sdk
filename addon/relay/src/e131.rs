//! E1.31 (sACN) for the relay: packets checked as the core does (components/zilloscope/e131.cpp: ESPHome's e131
//! component, with the length checks of esphome/esphome#23329) and placed the same way: 170 RGB lights per universe
//! from the first universe, light index = y * width + x.

pub const E131_PORT: u16 = 5568;
pub const LIGHTS_PER_UNIVERSE: usize = 170;
pub const CID_SIZE: usize = 16;
/// Framing layer options (ANSI E1.31-2025, 6.2.6).
pub const OPTION_PREVIEW_DATA: u8 = 0x80;
pub const OPTION_STREAM_TERMINATED: u8 = 0x40;

const ACN_ID: &[u8; 12] = b"ASC-E1.17\0\0\0";
const VALUES_AT: usize = 125; // DMX start code, then the values
const MAX_VALUES: usize = 513; // start code included

#[derive(Debug)]
pub struct E131Data<'a> {
    pub universe: u16,
    /// DMX values, start code excluded.
    pub values: &'a [u8],
    /// Source name of the sender.
    pub source: String,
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
    if packet.len() < VALUES_AT + 2 || &packet[4..16] != ACN_ID {
        return None;
    }
    if be32(packet, 18) != 4 || be32(packet, 40) != 2 || packet[117] != 2 || packet[VALUES_AT] != 0 {
        return None;
    }
    let count = be16(packet, 123) as usize;
    if !(1..=MAX_VALUES).contains(&count) || VALUES_AT + count > packet.len() {
        return None;
    }
    let name = &packet[44..108];
    let name = &name[..name.iter().position(|&b| b == 0).unwrap_or(name.len())];
    Some(E131Data {
        universe: be16(packet, 113),
        values: &packet[VALUES_AT + 1..VALUES_AT + count],
        source: String::from_utf8_lossy(name).into_owned(),
        cid: packet[22..22 + CID_SIZE].try_into().unwrap(),
        priority: packet[108],
        sequence: packet[111],
        options: packet[112],
    })
}

/// Renumbers an E1.31 data packet (its framing layer's universe).
pub fn set_universe(packet: &mut [u8], universe: u16) {
    packet[113..115].copy_from_slice(&universe.to_be_bytes());
}

/// Universes needed by `lights` RGB lights.
pub fn universe_count(lights: usize) -> usize {
    lights.div_ceil(LIGHTS_PER_UNIVERSE)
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
pub mod tests {
    use super::*;

    /// An E1.31 data packet, as web/simulator/tools/stream.ts builds them.
    pub fn packet(universe: u16, data: &[u8], sequence: u8, count_override: Option<u16>) -> Vec<u8> {
        source_packet(universe, data, sequence, count_override, &[0; CID_SIZE], 100, 0)
    }

    /// The same, from a given source, priority and options.
    pub fn source_packet(
        universe: u16,
        data: &[u8],
        sequence: u8,
        count_override: Option<u16>,
        cid: &[u8; CID_SIZE],
        priority: u8,
        options: u8,
    ) -> Vec<u8> {
        named_packet(universe, data, sequence, count_override, cid, priority, options, "megazillo-test")
    }

    /// The same, with a source name: at most 63 bytes, cut on a character's boundary.
    #[allow(clippy::too_many_arguments)]
    pub fn named_packet(
        universe: u16,
        data: &[u8],
        sequence: u8,
        count_override: Option<u16>,
        cid: &[u8; CID_SIZE],
        priority: u8,
        options: u8,
        name: &str,
    ) -> Vec<u8> {
        let mut end = name.len().min(63);
        while !name.is_char_boundary(end) {
            end -= 1;
        }
        let length = 126 + data.len();
        let mut p = vec![0u8; length];
        p[0..2].copy_from_slice(&0x0010u16.to_be_bytes());
        p[4..16].copy_from_slice(ACN_ID);
        p[16..18].copy_from_slice(&(0x7000 | (length - 16) as u16).to_be_bytes());
        p[18..22].copy_from_slice(&4u32.to_be_bytes());
        p[38..40].copy_from_slice(&(0x7000 | (length - 38) as u16).to_be_bytes());
        p[40..44].copy_from_slice(&2u32.to_be_bytes());
        p[22..22 + CID_SIZE].copy_from_slice(cid);
        p[44..44 + end].copy_from_slice(&name.as_bytes()[..end]);
        p[108] = priority;
        p[111] = sequence;
        p[112] = options;
        p[113..115].copy_from_slice(&universe.to_be_bytes());
        p[115..117].copy_from_slice(&(0x7000 | (length - 115) as u16).to_be_bytes());
        p[117] = 0x02;
        p[118] = 0xa1;
        p[121..123].copy_from_slice(&1u16.to_be_bytes());
        p[123..125].copy_from_slice(&count_override.unwrap_or(data.len() as u16 + 1).to_be_bytes());
        p[126..].copy_from_slice(data);
        p
    }

    fn hex(text: &str) -> Vec<u8> {
        (0..text.len()).step_by(2).map(|i| u8::from_str_radix(&text[i..i + 2], 16).unwrap()).collect()
    }

    /// tests/e131-packets/packets.txt, shared with the cast and the display: the test packets are those bytes, and
    /// the reader gives back what they carry.
    #[test]
    fn shared_packets() {
        let text = include_str!("../../../tests/e131-packets/packets.txt");
        let lines: Vec<&str> = text.lines().filter(|line| !line.is_empty() && !line.starts_with('#')).collect();
        assert_eq!(lines.len(), 4);
        for line in lines {
            let f: Vec<&str> = line.split_whitespace().collect();
            let (universe, sequence, priority) = (f[1].parse().unwrap(), f[2].parse().unwrap(), f[4].parse().unwrap());
            let options = u8::from_str_radix(f[3], 16).unwrap();
            let cid: [u8; CID_SIZE] = hex(f[5]).try_into().unwrap();
            let values: Vec<u8> = (0..f[8].parse::<usize>().unwrap()).map(|i| i as u8).collect();
            let bytes = hex(f[9]);
            let name = String::from_utf8(hex(f[6])).unwrap();
            let written = named_packet(universe, &values, sequence, None, &cid, priority, options, &name);
            assert_eq!(written, bytes, "{}: written", f[0]);
            let data = parse(&bytes).unwrap_or_else(|| panic!("{}: refused", f[0]));
            assert_eq!((data.universe, data.sequence, data.options, data.priority), (universe, sequence, options, priority));
            assert_eq!((data.cid, data.values), (cid, &values[..]), "{}", f[0]);
            assert_eq!(data.source.as_bytes(), hex(f[7]), "{}: the name sent", f[0]);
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
        assert_eq!(data.source, "megazillo-test");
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
        let p = source_packet(7, &[1, 2, 3], 9, None, &cid, 150, OPTION_STREAM_TERMINATED);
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
}
