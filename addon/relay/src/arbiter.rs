//! E1.31 source arbitration (ANSI E1.31-2025), with the rules of ESPHome's e131 component (arbitrate_sources,
//! esphome/esphome#23329, merged in 573f036c), as the firmware applies them (components/zilloscope/e131_arbiter.h),
//! so that the relay and the display pick the same source. Per universe:
//! - one source: the highest priority wins, and at equal priority the lowest CID (6.2.3, 6.2.3.3);
//! - a Stream_Terminated packet drops its source at once, its values ignored (6.2.6);
//! - a source silent for 2.5 s is dropped (network data loss, 6.7.1, annex A);
//! - once the source has left, sources below the best one it kept out (the runner-up) are ignored until a source
//!   of at least that priority sends, or until the runner-up has been silent for 2.5 s;
//! - a source pushed aside becomes the runner-up, timed from its last packet, unless the runner-up kept until then
//!   is higher (the source lowered its priority), or equal and heard later; after a handoff the runner-up stays;
//! - Preview_Data packets, priorities above 200 and out-of-sequence packets of the source are ignored.
//!
//! The scenarios of tests/e131-arbitration/ are replayed by both versions. Times are milliseconds from any origin,
//! wrapping around.

use crate::e131::{CID_SIZE, E131Data, OPTION_PREVIEW_DATA, OPTION_STREAM_TERMINATED};

pub const MAX_PRIORITY: u8 = 200;
pub const DATA_LOSS_TIMEOUT_MS: u32 = 2500;
const SEQUENCE_WINDOW: i8 = -20; // a difference in (-20, 0] is out of sequence

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Decision {
    /// Not shown, not forwarded.
    Ignore,
    /// Not shown: a source kept out by the universe's source. The relay forwards a few of them (one per second and
    /// universe), so that the display knows the source that takes over at a handoff, as the relay does.
    KeptOut,
    /// Values of the universe's source.
    Apply,
    /// A new source: its values, and black for the lights it does not send.
    TakeOver,
    /// The universe's source terminated its stream (each of its termination packets, sent three times for
    /// safety): not shown, but forwarded, so that the display hands over at once too (the firmware counts it as
    /// ignored).
    Ended,
}

#[derive(Clone, Default)]
struct Universe {
    cid: [u8; CID_SIZE],
    last_ms: u32,
    runner_up_ms: u32,
    priority: u8,
    sequence: u8,
    runner_up_priority: u8,
    active: bool,
    has_runner_up: bool,
    ended: bool, // `cid` terminated its stream
}

impl Universe {
    fn current(&self, now_ms: u32) -> bool {
        self.active && now_ms.wrapping_sub(self.last_ms) < DATA_LOSS_TIMEOUT_MS
    }

    fn runner_up_current(&self, now_ms: u32) -> bool {
        self.has_runner_up && now_ms.wrapping_sub(self.runner_up_ms) < DATA_LOSS_TIMEOUT_MS
    }
}

pub struct Arbiter {
    first_universe: u16,
    universes: Vec<Universe>,
}

impl Arbiter {
    pub fn new(first_universe: u16, universe_count: usize) -> Self {
        Self { first_universe, universes: vec![Universe::default(); universe_count] }
    }

    fn index(&self, universe: u16) -> Option<usize> {
        let index = (universe as usize).checked_sub(self.first_universe as usize)?;
        (index < self.universes.len()).then_some(index)
    }

    /// What to do with a parsed packet received at `now_ms`.
    pub fn decide(&mut self, data: &E131Data, now_ms: u32) -> Decision {
        if data.options & OPTION_PREVIEW_DATA != 0 || data.priority > MAX_PRIORITY {
            return Decision::Ignore;
        }
        let Some(index) = self.index(data.universe) else { return Decision::Ignore };
        let u = &mut self.universes[index];

        // Network data loss: the source, or the runner-up, has been silent for the timeout.
        if u.active && !u.current(now_ms) {
            u.active = false;
        }
        if u.has_runner_up && !u.runner_up_current(now_ms) {
            u.has_runner_up = false;
        }

        let terminated = data.options & OPTION_STREAM_TERMINATED != 0;
        let by_cid = data.cid.cmp(&u.cid);
        if terminated && u.ended && by_cid.is_eq() {
            return Decision::Ended;
        }
        if u.active && by_cid.is_eq() {
            if terminated {
                u.active = false;
                u.ended = true;
                return Decision::Ended;
            }
            let diff = data.sequence.wrapping_sub(u.sequence) as i8;
            if diff <= 0 && diff > SEQUENCE_WINDOW {
                return Decision::Ignore; // out of sequence
            }
            u.priority = data.priority;
            u.sequence = data.sequence;
            u.last_ms = now_ms;
            return Decision::Apply;
        }
        if terminated {
            return Decision::Ignore; // another source ends its stream
        }

        let kept_out = if u.active {
            data.priority < u.priority || (data.priority == u.priority && by_cid.is_gt())
        } else {
            u.has_runner_up && data.priority < u.runner_up_priority
        };
        if kept_out {
            // The best source kept out by the current one is remembered for the handoff.
            if u.active && (!u.has_runner_up || data.priority >= u.runner_up_priority) {
                u.runner_up_priority = data.priority;
                u.runner_up_ms = now_ms;
                u.has_runner_up = true;
            }
            return Decision::KeptOut;
        }

        // Takeover. A source pushed aside becomes the runner-up, timed from its last packet, unless the runner-up
        // kept until then is higher, or equal and heard later; after a handoff that runner-up stays.
        if u.active
            && (!u.has_runner_up
                || u.runner_up_priority < u.priority
                || (u.runner_up_priority == u.priority
                    && now_ms.wrapping_sub(u.last_ms) < now_ms.wrapping_sub(u.runner_up_ms)))
        {
            u.has_runner_up = true;
            u.runner_up_priority = u.priority;
            u.runner_up_ms = u.last_ms;
        }
        u.cid = data.cid;
        u.priority = data.priority;
        u.sequence = data.sequence;
        u.last_ms = now_ms;
        u.active = true;
        u.ended = false;
        Decision::TakeOver
    }

    /// Some universe has a source that has neither terminated nor been silent for the timeout, or a source kept
    /// out that still sends and takes over at its next packet (a still frame is resent only every second or so):
    /// the stream goes on across a handoff.
    pub fn live(&self, now_ms: u32) -> bool {
        self.universes.iter().any(|u| u.current(now_ms) || u.runner_up_current(now_ms))
    }

    /// Forgets the sources silent for the timeout. To call often (each frame): a source gone without its end packet
    /// would otherwise come back when the millisecond clock wraps around, 49.7 days later.
    pub fn expire(&mut self, now_ms: u32) {
        for u in &mut self.universes {
            if u.active && !u.current(now_ms) {
                u.active = false;
            }
            if u.has_runner_up && !u.runner_up_current(now_ms) {
                u.has_runner_up = false;
            }
        }
    }

    /// The CID of a universe's source at `now_ms`.
    #[cfg(test)]
    pub fn source(&self, universe: u16, now_ms: u32) -> Option<[u8; CID_SIZE]> {
        let u = &self.universes[self.index(universe)?];
        u.current(now_ms).then_some(u.cid)
    }

    /// Whether `cid` is the source of at least one universe at `now_ms`.
    pub fn shows(&self, cid: &[u8; CID_SIZE], now_ms: u32) -> bool {
        self.universes.iter().any(|u| u.current(now_ms) && &u.cid == cid)
    }
}

#[cfg(test)]
mod tests {
    use std::collections::BTreeMap;
    use std::path::PathBuf;

    use super::*;
    use crate::e131::{parse, write_packet};

    /// A packet of a source, as a foreign one sends it (any priority, 255 too)
    fn source_packet(
        universe: u16,
        values: &[u8],
        sequence: u8,
        cid: &[u8; CID_SIZE],
        priority: u8,
        options: u8,
    ) -> Vec<u8> {
        let mut p = Vec::new();
        write_packet(&mut p, cid, "megazillo-test", priority, universe, sequence, options, values);
        p
    }

    fn parse_cid(hex: &str) -> [u8; CID_SIZE] {
        assert_eq!(hex.len(), 2 * CID_SIZE, "CID {hex}");
        let mut cid = [0u8; CID_SIZE];
        for (i, byte) in cid.iter_mut().enumerate() {
            *byte = u8::from_str_radix(&hex[2 * i..2 * i + 2], 16).unwrap();
        }
        cid
    }

    /// Replays one scenario file (format: tests/e131-arbitration/README.md); the failures, one per line.
    fn replay(path: &PathBuf) -> Vec<String> {
        let name = path.file_name().unwrap().to_string_lossy().into_owned();
        let text = std::fs::read_to_string(path).unwrap();
        let mut arbiter = Arbiter::new(1, 0);
        let mut sources: BTreeMap<String, [u8; CID_SIZE]> = BTreeMap::new();
        let mut failures = Vec::new();
        for (number, line) in text.lines().enumerate() {
            let line = line.split('#').next().unwrap();
            let words: Vec<&str> = line.split_whitespace().collect();
            let Some(&op) = words.first() else { continue };
            let at = format!("{name}:{}", number + 1);
            let int = |i: usize| -> u32 { words[i].parse().unwrap_or_else(|_| panic!("{at}: number expected")) };
            match op {
                "universes" => arbiter = Arbiter::new(int(1) as u16, int(2) as usize),
                "source" => {
                    sources.insert(words[1].to_string(), parse_cid(words[2]));
                }
                "packet" => {
                    let cid = sources.get(words[2]).unwrap_or_else(|| panic!("{at}: unknown source"));
                    let mut options = 0;
                    let mut expected = "";
                    let mut i = 6;
                    while i < words.len() {
                        match words[i] {
                            "terminated" => options |= OPTION_STREAM_TERMINATED,
                            "preview" => options |= OPTION_PREVIEW_DATA,
                            "->" => {
                                expected = words[i + 1];
                                i += 1;
                            }
                            other => panic!("{at}: unknown word {other}"),
                        }
                        i += 1;
                    }
                    let p = source_packet(int(4) as u16, &[1; 510], int(5) as u8, cid, int(3) as u8, options);
                    let decision = arbiter.decide(&parse(&p).unwrap(), int(1));
                    let actual = match decision {
                        Decision::Apply => "apply",
                        Decision::TakeOver => "take_over",
                        // Not shown, as in the firmware.
                        Decision::Ignore | Decision::KeptOut | Decision::Ended => "ignore",
                    };
                    if actual != expected {
                        failures.push(format!("{at}: {actual}, expected {expected}"));
                    }
                }
                "shows" => {
                    let shown = arbiter.source(int(2) as u16, int(1));
                    let actual = sources
                        .iter()
                        .find(|(_, cid)| Some(**cid) == shown)
                        .map_or("none".to_string(), |(name, _)| name.clone());
                    if actual != words[3] {
                        failures.push(format!("{at}: universe {} shows {actual}, expected {}", words[2], words[3]));
                    }
                }
                "live" => {
                    arbiter.expire(int(1)); // as each frame does
                    let actual = if arbiter.live(int(1)) { "yes" } else { "no" };
                    if actual != words[2] {
                        failures.push(format!("{at}: live {actual}, expected {}", words[2]));
                    }
                }
                other => failures.push(format!("{at}: unknown instruction {other}")),
            }
        }
        failures
    }

    #[test]
    fn shared_scenarios() {
        let dir = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../tests/e131-arbitration");
        let mut files: Vec<PathBuf> = std::fs::read_dir(&dir)
            .unwrap_or_else(|e| panic!("{}: {e}", dir.display()))
            .map(|entry| entry.unwrap().path())
            .filter(|path| path.extension().is_some_and(|e| e == "txt"))
            .collect();
        files.sort();
        assert!(files.len() >= 7, "scenarios found: {}", files.len());
        let failures: Vec<String> = files.iter().flat_map(replay).collect();
        assert!(failures.is_empty(), "{}", failures.join("\n"));
    }

    #[test]
    fn the_source_s_termination_is_told_apart() {
        let mut arbiter = Arbiter::new(1, 1);
        let a = parse_cid("00000000000000000000000000000001");
        let b = parse_cid("00000000000000000000000000000002");
        let decide = |arbiter: &mut Arbiter, cid: &[u8; CID_SIZE], seq: u8, options: u8, t: u32| {
            let p = source_packet(1, &[1; 510], seq, cid, 100, options);
            arbiter.decide(&parse(&p).unwrap(), t)
        };
        assert_eq!(decide(&mut arbiter, &a, 0, 0, 0), Decision::TakeOver);
        assert!(arbiter.shows(&a, 0) && !arbiter.shows(&b, 0));
        assert_eq!(decide(&mut arbiter, &b, 0, OPTION_STREAM_TERMINATED, 1), Decision::Ignore);
        assert_eq!(decide(&mut arbiter, &b, 0, 0, 1), Decision::KeptOut); // equal priority, higher CID
        assert_eq!(decide(&mut arbiter, &a, 1, OPTION_STREAM_TERMINATED, 2), Decision::Ended);
        assert_eq!(decide(&mut arbiter, &a, 2, OPTION_STREAM_TERMINATED, 3), Decision::Ended);
        assert!(arbiter.live(3), "b, kept out, still sends");
        assert!(!arbiter.live(1 + DATA_LOSS_TIMEOUT_MS + 1));
    }
}
