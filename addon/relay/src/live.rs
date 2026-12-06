//! A live effect followed by the cards (components/zilloscope_web/live_feature.h): an effect that draws what the
//! display senses (its IMU) and saves its state. While a card shows one (`{"t":"watch","live":true}`), the relay
//! subscribes to the device's live feature on its web channel (paint.rs, the same connection as the paint mode's
//! drawing) and passes each message on, as it came, to the cards that watch: a snapshot's parts (SNAPSHOT), then the
//! values of each step (SENSED). A card that arrives gets at once what the relay keeps (LiveCache): the last whole
//! snapshot and the values since; the next snapshot comes within 10 s and replaces them. The card's mirror module reads
//! them (zsm_live) and draws the device's very frames.

use std::collections::VecDeque;

use axum::body::Bytes;

use crate::protocol::{HEADER, LIVE_SENSED as SENSED, LIVE_SNAPSHOT as SNAPSHOT};

/// Values kept after a snapshot: one comes every 10 s (75 messages of 4 steps), a margin beyond.
const MAX_VALUES: usize = 120;

/// What a card arriving now needs: the last whole snapshot (its parts) and the values sent since
/// (web/common/live-cache.ts does the same for the simulator's page).
#[derive(Default)]
pub struct LiveCache {
    snapshot: Vec<Bytes>,
    values: VecDeque<Bytes>,
    building: Vec<Bytes>, // the parts of the snapshot being sent
}

impl LiveCache {
    /// A message of the feature, as the device sent it.
    pub fn add(&mut self, message: &Bytes) {
        match message.get(1) {
            Some(&SNAPSHOT) if message.len() >= HEADER + 4 => {
                let (index, count) = (message[HEADER + 2] as usize, message[HEADER + 3] as usize);
                if index == 0 {
                    self.building.clear();
                }
                if index != self.building.len() {
                    self.building.clear(); // a part missed: wait for the next snapshot
                    return;
                }
                self.building.push(message.clone());
                if self.building.len() == count {
                    self.snapshot = std::mem::take(&mut self.building);
                    self.values.clear();
                }
            }
            Some(&SENSED) if !self.snapshot.is_empty() => {
                self.values.push_back(message.clone());
                if self.values.len() > MAX_VALUES {
                    self.values.pop_front();
                }
            }
            _ => {}
        }
    }

    /// In order: the snapshot's parts, then the values; nothing before a whole snapshot.
    pub fn messages(&self) -> Vec<Bytes> {
        self.snapshot.iter().chain(self.values.iter()).cloned().collect()
    }

    pub fn len(&self) -> usize {
        self.snapshot.len() + self.values.len()
    }

    pub fn clear(&mut self) {
        *self = Self::default();
    }
}

/// Whether a message of the device is one of the live feature's to pass on (SNAPSHOT or SENSED).
pub fn is_live(kind: u8) -> bool {
    kind == SNAPSHOT || kind == SENSED
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::protocol::VERSION;

    fn part(number: u8, index: u8, count: u8) -> Bytes {
        Bytes::from(vec![VERSION, SNAPSHOT, 0, number, 0, index, count, 0xa0 + index])
    }

    fn values(n: u8) -> Bytes {
        Bytes::from(vec![VERSION, SENSED, 0, 1, n, 0, 0, 0, 0])
    }

    #[test]
    fn the_last_snapshot_then_the_values_since() {
        let mut cache = LiveCache::default();
        cache.add(&values(1));
        assert!(cache.messages().is_empty(), "values before any snapshot: nothing to follow from");
        cache.add(&part(1, 0, 2));
        assert!(cache.messages().is_empty(), "half a snapshot");
        cache.add(&part(1, 1, 2));
        cache.add(&values(2));
        cache.add(&values(3));
        assert_eq!(cache.messages(), [part(1, 0, 2), part(1, 1, 2), values(2), values(3)]);
        cache.add(&part(2, 0, 1));
        assert_eq!(cache.messages(), [part(2, 0, 1)], "the next snapshot replaces it all");
    }

    #[test]
    fn a_snapshot_with_a_part_missed_is_not_kept() {
        let mut cache = LiveCache::default();
        cache.add(&part(1, 0, 1));
        cache.add(&part(2, 0, 3));
        cache.add(&part(2, 2, 3));
        cache.add(&values(4));
        assert_eq!(cache.messages(), [part(1, 0, 1), values(4)]);
        cache.clear();
        assert_eq!(cache.len(), 0);
    }

    #[test]
    fn values_bounded() {
        let mut cache = LiveCache::default();
        cache.add(&part(1, 0, 1));
        for i in 0..500 {
            cache.add(&values((i % 256) as u8));
        }
        assert_eq!(cache.len(), 1 + MAX_VALUES);
        assert!(is_live(SENSED) && is_live(SNAPSHOT) && !is_live(HEADER as u8));
    }
}
