//! Sends frames to one target over E1.31: every universe of a new frame; an unchanged frame three times in all, one
//! frame period apart, then about once a second (E1.31 6.6.2, under the receivers' 2.5 s timeout: a still picture or
//! a pause keeps the stream); three Stream_Terminated packets per universe at the end (6.2.6), carrying the last
//! values. A frame identical to the previous one counts as unchanged: a still scene of a video costs no more than a
//! picture.

use std::io;
use std::net::SocketAddr;
use std::time::{Duration, Instant};

use tokio::net::UdpSocket;

use crate::e131::{self, OPTION_STREAM_TERMINATED, Source};
use crate::logging::log;

/// An unchanged frame is sent again at most this long after the previous one.
pub const KEEP_ALIVE: Duration = Duration::from_millis(1000);
/// Packets of a new frame, or of the end, sent this many times in all.
const REPEATS: u8 = 3;

#[derive(Default, Debug, Clone, Copy)]
pub struct Stats {
    pub frames: u64,
    pub packets: u64,
    pub errors: u64,
}

pub struct Sender {
    socket: UdpSocket,
    target: SocketAddr,
    source: Source,
    first_universe: u16,
    sequences: Vec<u8>,
    last: Vec<u8>,
    last_sent: Option<Instant>,
    repeats_left: u8,
    period: Duration,
    packet: Vec<u8>,
    error_logged: bool,
    pub stats: Stats,
}

impl Sender {
    pub async fn new(
        target: SocketAddr,
        source: Source,
        first_universe: u16,
        lights: usize,
        fps: u32,
    ) -> io::Result<Self> {
        Ok(Self {
            socket: UdpSocket::bind(("0.0.0.0", 0)).await?,
            target,
            source,
            first_universe,
            sequences: vec![0; e131::universe_count(lights)],
            last: vec![0; lights * 3],
            last_sent: None,
            repeats_left: 0,
            period: Duration::from_secs_f64(1.0 / fps.max(1) as f64),
            packet: Vec::with_capacity(640),
            error_logged: false,
            stats: Stats::default(),
        })
    }

    /// A frame (RGB, 3 bytes per light, rows from the top-left corner), at most one per frame period.
    pub async fn frame(&mut self, rgb: &[u8]) {
        let n = self.last.len().min(rgb.len());
        self.stats.frames += 1;
        if self.last_sent.is_some() && self.last[..n] == rgb[..n] {
            self.repeat(true).await;
            return;
        }
        self.last[..n].copy_from_slice(&rgb[..n]);
        self.repeats_left = REPEATS - 1;
        self.send_all(0).await;
    }

    /// To call often (at the frame rate) when frames may stop coming: repeats an unchanged frame as E1.31 asks.
    pub async fn tick(&mut self) {
        self.repeat(false).await;
    }

    /// `period_due`: a frame period has passed (a frame came), else it is checked.
    async fn repeat(&mut self, period_due: bool) {
        let Some(at) = self.last_sent else { return };
        let elapsed = at.elapsed();
        // A little early is still on time: ticks and frames do not fall exactly one period apart.
        if self.repeats_left > 0 && (period_due || elapsed + self.period / 4 >= self.period) {
            self.repeats_left -= 1;
            self.send_all(0).await;
        } else if self.repeats_left == 0 && elapsed >= KEEP_ALIVE {
            self.send_all(0).await;
        }
    }

    /// The end of the stream: receivers hand over at once instead of after their timeout.
    pub async fn terminate(&mut self) {
        if self.last_sent.is_none() {
            return; // nothing was sent
        }
        for _ in 0..REPEATS {
            self.send_all(OPTION_STREAM_TERMINATED).await;
        }
        self.last_sent = None;
    }

    async fn send_all(&mut self, options: u8) {
        for index in 0..self.sequences.len() {
            let universe = self.first_universe.wrapping_add(index as u16);
            let sequence = self.sequences[index];
            self.sequences[index] = sequence.wrapping_add(1);
            let values = e131::universe_values(&self.last, index);
            e131::data_packet(&mut self.packet, &self.source, universe, sequence, options, values);
            match self.socket.send_to(&self.packet, self.target).await {
                Ok(_) => self.stats.packets += 1,
                Err(error) => {
                    // A network that drops for a while does not stop the stream.
                    self.stats.errors += 1;
                    if !self.error_logged {
                        self.error_logged = true;
                        log(&format!("send to {}: {error}", self.target));
                    }
                }
            }
        }
        self.last_sent = Some(Instant::now());
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    async fn receiver() -> (UdpSocket, SocketAddr) {
        let socket = UdpSocket::bind(("127.0.0.1", 0)).await.unwrap();
        let address = socket.local_addr().unwrap();
        (socket, address)
    }

    /// (universe, sequence, options, values) of the packets waiting on `socket`.
    async fn drain(socket: &UdpSocket) -> Vec<(u16, u8, u8, Vec<u8>)> {
        let mut out = Vec::new();
        let mut buffer = [0u8; 700];
        while let Ok(Ok(length)) = tokio::time::timeout(Duration::from_millis(50), socket.recv(&mut buffer)).await {
            let p = &buffer[..length];
            out.push((u16::from_be_bytes([p[113], p[114]]), p[111], p[112], p[126..].to_vec()));
        }
        out
    }

    fn source() -> Source {
        Source { cid: [7; 16], name: "test".into(), priority: 150 }
    }

    #[tokio::test]
    async fn a_still_frame_goes_three_times_then_once_a_second() {
        let (socket, address) = receiver().await;
        let lights = 192 * 64;
        let mut sender = Sender::new(address, source(), 5, lights, 30).await.unwrap();
        let period = Duration::from_millis(34);
        let rgb: Vec<u8> = (0..lights * 3).map(|i| (i % 251) as u8).collect();
        sender.frame(&rgb).await;
        sender.tick().await; // too early: nothing
        let first = drain(&socket).await;
        assert_eq!(first.len(), 73, "no repeat within a frame period");
        assert_eq!((first[0].0, first[72].0), (5, 77));
        assert_eq!(first[1].3, rgb[510..1020]);
        assert_eq!(first[72].3.len(), 144);
        for _ in 0..3 {
            tokio::time::sleep(period).await;
            sender.tick().await; // the third copy was the last at the frame rate
        }
        let repeats = drain(&socket).await;
        assert_eq!(repeats.len(), 2 * 73);
        assert_eq!(repeats.iter().filter(|p| p.0 == 5).map(|p| p.1).collect::<Vec<_>>(), [1, 2]);
        tokio::time::sleep(KEEP_ALIVE).await;
        sender.tick().await;
        sender.tick().await;
        assert_eq!(drain(&socket).await.len(), 73, "one keep-alive frame");
        assert_eq!(sender.stats.frames, 1);
    }

    #[tokio::test]
    async fn an_identical_frame_counts_as_unchanged() {
        let (socket, address) = receiver().await;
        let mut sender = Sender::new(address, source(), 1, 340, 30).await.unwrap();
        let (a, b) = ([1u8; 340 * 3], [2u8; 340 * 3]);
        for _ in 0..6 {
            sender.frame(&a).await; // a video that stops moving
        }
        assert_eq!(drain(&socket).await.len(), 3 * 2, "three copies, then quiet");
        sender.frame(&b).await;
        let next = drain(&socket).await;
        assert_eq!(next.len(), 2);
        assert_eq!(next[0].3, b[..510]);
        assert_eq!(sender.stats.frames, 7);
    }

    #[tokio::test]
    async fn the_end_is_three_terminated_packets_with_the_last_values() {
        let (socket, address) = receiver().await;
        let mut sender = Sender::new(address, source(), 1, 340, 30).await.unwrap();
        sender.terminate().await;
        assert!(drain(&socket).await.is_empty(), "no end without a stream");
        sender.frame(&[3; 340 * 3]).await;
        drain(&socket).await;
        sender.terminate().await;
        let end = drain(&socket).await;
        assert_eq!(end.len(), 3 * 2);
        assert!(end.iter().all(|p| p.2 == OPTION_STREAM_TERMINATED && p.3 == [3; 510]));
        assert_eq!(end.iter().filter(|p| p.0 == 1).map(|p| p.1).collect::<Vec<_>>(), [1, 2, 3]);
        sender.tick().await;
        assert!(drain(&socket).await.is_empty(), "silent after the end");
    }
}
