/* Built-in E1.31 sources of the test bench: a test pattern sent to the simulated device as an outside sender would
   (tools/stream.ts, pixel-cast), without any tool. Two of them, to try the arbitration of sources: each has its own
   CID (source 1 the lower, so it wins at equal priority), its name and its priority. The packets go through the same
   path as the UDP ones (e131.ts), so the device enters the stream mode by itself and the E1.31 report counts them.
   Stopping a source sends the three Stream_Terminated packets per universe (ANSI E1.31-2025 section 6.2.6). */
import { e131Packet, LIGHTS_PER_UNIVERSE, makePattern, STREAM_TERMINATED, type Header } from './e131-packets.js';
import type { E131Stats } from './e131.js';
import type { Firmware } from './firmware.js';

const FPS = 30;

interface Running {
  header: Header;
  pattern: (frame: number) => Uint8Array;
  frame: number;
  sequences: Map<number, number>;
  last?: Uint8Array;
  timer: NodeJS.Timeout;
}

function parseColor(text: string | undefined): [number, number, number] {
  const hex = (text ?? '').replace(/^#/, '');
  if (!/^[0-9a-fA-F]{6}$/.test(hex)) return [255, 255, 255];
  return [0, 2, 4].map((i) => parseInt(hex.slice(i, i + 2), 16)) as [number, number, number];
}

export class BuiltinSources {
  private readonly running = new Map<number, Running>();

  constructor(private readonly firmware: () => Firmware, private readonly e131: E131Stats,
              private readonly log: (line: string) => void) {}

  /* Starts (or changes) source `slot` (1 or 2); false for an unknown pattern or slot */
  start(slot: number, patternName: string, priority: number, color?: string): boolean {
    if (slot !== 1 && slot !== 2) return false;
    const firmware = this.firmware();
    const pattern = makePattern(patternName, firmware.width, firmware.height, parseColor(color));
    if (!pattern) return false;
    const cid = Buffer.alloc(16);
    cid.write('zs-sim-source', 'latin1');
    cid[15] = slot;
    const header: Header = { cid, sourceName: `simulator source ${slot}`, priority: Math.max(0, Math.min(200, Math.round(priority))) };
    const previous = this.running.get(slot);
    if (previous) clearInterval(previous.timer);
    const source: Running = { header, pattern, frame: previous?.frame ?? 0, sequences: previous?.sequences ?? new Map(),
                              last: previous?.last, timer: setInterval(() => this.send(source, 0), 1000 / FPS) };
    this.running.set(slot, source);
    this.log(`e131: built-in source ${slot}: ${patternName}, priority ${header.priority}`);
    return true;
  }

  stop(slot: number): void {
    const source = this.running.get(slot);
    if (!source) return;
    clearInterval(source.timer);
    this.running.delete(slot);
    for (let round = 0; round < 3; round++) this.send(source, STREAM_TERMINATED);
    this.log(`e131: built-in source ${slot} stopped (stream terminated)`);
  }

  /* One frame of `source`, in every universe of the device; the terminated packets carry the last frame */
  private send(source: Running, options: number): void {
    const firmware = this.firmware();
    const { first, count } = firmware.e131Universes();
    let pixels = source.last;
    if (!options || !pixels) {
      pixels = source.pattern(source.frame++);
      source.last = pixels.slice();
    }
    for (let u = 0; u < count; u++) {
      const universe = first + u;
      const sequence = source.sequences.get(universe) ?? 0;
      source.sequences.set(universe, (sequence + 1) & 0xff);
      const data = pixels.subarray(u * LIGHTS_PER_UNIVERSE * 3, Math.min(pixels.length, (u + 1) * LIGHTS_PER_UNIVERSE * 3));
      this.e131.inject(e131Packet(source.header, universe, sequence, options, data), source.header.sourceName);
    }
  }
}
