/* E1.31 (sACN) reception for the stream mode: UDP 5568, unicast and multicast (one group per universe,
   239.255.<hi>.<lo>; the device itself listens in unicast). Packets go to the firmware as they come; the
   controller checks, arbitrates and places them, and enters the stream mode by itself
   (components/zilloscope/controller.h, e131.h, e131_arbiter.h). */
import { createSocket } from 'node:dgram';

import type { Firmware } from './firmware.js';

export const E131_PORT = 5568;

export interface E131Stats {
  packets: number;  // shown (kept by the arbitration)
  ignored: number;
  sources: Set<string>;
  /* A packet from the simulator itself (built-in sources, server/e131-source.ts), as if received from `from` */
  inject(packet: Uint8Array, from: string): void;
}

export const E131_REPORT_MS = 10_000;

/* port: UDP port of this simulator (<project>.simulator.json "e131_port"): each simulator of the PC has its own, a
   unicast packet reaching only one of the sockets bound to a port. */
export function startE131(firmware: () => Firmware, log: (line: string) => void, port = E131_PORT): E131Stats {
  const receive = (packet: Uint8Array, from: string) => {
    if (firmware().e131(packet)) {
      stats.packets++;
      if (!stats.sources.has(from)) {
        stats.sources.add(from);
        log(`e131: stream from ${from}`);
      }
    } else {
      stats.ignored++;
    }
  };
  const stats: E131Stats = { packets: 0, ignored: 0, sources: new Set(), inject: receive };
  const socket = createSocket({ type: 'udp4', reuseAddr: true });
  startReport(firmware, stats, log);
  socket.on('error', (error) => log(`e131: ${error.message}`));
  socket.on('message', (packet, remote) => receive(packet, remote.address));
  socket.bind(port, () => {
    const { first, count } = firmware().e131Universes();
    let joined = 0;
    for (let u = first; u < first + count; u++) {
      try {
        socket.addMembership(`239.255.${(u >> 8) & 255}.${u & 255}`);
        joined++;
      } catch {
        // no multicast route (WSL, no network): unicast still works
      }
    }
    log(`e131: listening on UDP ${port}, universes ${first}-${first + count - 1}` +
        (joined ? `, multicast joined (${joined})` : ', unicast only'));
  });
  return stats;
}

/* Every 10 s while datagrams come in, the same line as the device (zilloscope_esphome.cpp, report_e131_): datagrams
   read, packets shown, packets lost on the way (missing - late) and late ones, from the sequence counters. The
   firmware may be reloaded (new WebAssembly): its counters then start again from 0. */
function startReport(firmware: () => Firmware, stats: E131Stats, log: (line: string) => void): void {
  let last = { at: Date.now(), datagrams: 0, ...firmware().e131Counts() };
  setInterval(() => {
    const now = Date.now();
    const datagrams = stats.packets + stats.ignored;
    const counts = firmware().e131Counts();
    if (counts.packets < last.packets || counts.missing < last.missing || counts.late < last.late)
      last = { ...last, ...{ packets: 0, missing: 0, late: 0 } };
    if (datagrams !== last.datagrams) {
      const seconds = (now - last.at) / 1000;
      const shown = counts.packets - last.packets;
      const late = counts.late - last.late;
      const lost = Math.max(0, counts.missing - last.missing - late);
      const percent = shown + lost > 0 ? (100 * lost) / (shown + lost) : 0;
      log(`e131: ${((datagrams - last.datagrams) / seconds).toFixed(0)} datagrams/s, ` +
          `${(shown / seconds).toFixed(0)} shown/s, lost ${lost} (${percent.toFixed(2)} %), late ${late}, ` +
          `over ${seconds.toFixed(0)} s`);
    }
    last = { at: now, datagrams, ...counts };
  }, E131_REPORT_MS).unref();
}
