/* E1.31 (sACN) data packets and test patterns, shared by the stream tool (tools/stream.ts) and the simulator's
   built-in sources (server/e131-source.ts). Frames are laid out as the device expects them: light index =
   y * width + x, 170 RGB lights per universe. */
export { PATTERNS } from '../shared/messages.js';

export const LIGHTS_PER_UNIVERSE = 170;

/* ---- E1.31 packets (ANSI E1.31-2025 data packet, same layout since 2009) */

export const PREVIEW_DATA = 0x80;       // options bit 7 (section 6.2.6)
export const STREAM_TERMINATED = 0x40;  // options bit 6

export interface Header { cid: Buffer; sourceName: string; priority: number }

/* The source name's bytes: at most 63 (the field is 64 with its NUL), cut on a character's boundary. Cut by
   characters instead, a name of accented letters overflowed the field onto the priority. */
export function sourceName(name: string): Uint8Array {
  const bytes = new TextEncoder().encode(name);
  let end = Math.min(bytes.length, 63);
  while (end > 0 && end < bytes.length && (bytes[end] & 0xc0) === 0x80) end--;
  return bytes.subarray(0, end);
}

export function e131Packet(header: Header, universe: number, sequence: number, options: number, data: Uint8Array): Buffer {
  const length = 126 + data.length;
  const p = Buffer.alloc(length);
  // Root layer
  p.writeUInt16BE(0x0010, 0);                           // preamble size
  p.writeUInt16BE(0x0000, 2);                           // postamble size
  p.write('ASC-E1.17\0\0\0', 4, 'latin1');              // ACN packet identifier
  p.writeUInt16BE(0x7000 | (length - 16), 16);          // flags and length
  p.writeUInt32BE(0x00000004, 18);                      // VECTOR_ROOT_E131_DATA
  header.cid.copy(p, 22);
  // Framing layer
  p.writeUInt16BE(0x7000 | (length - 38), 38);
  p.writeUInt32BE(0x00000002, 40);                      // VECTOR_E131_DATA_PACKET
  p.set(sourceName(header.sourceName), 44);             // null-terminated: the buffer is zeroed
  p.writeUInt8(header.priority, 108);
  p.writeUInt16BE(0, 109);                              // synchronization address
  p.writeUInt8(sequence & 0xff, 111);
  p.writeUInt8(options, 112);
  p.writeUInt16BE(universe, 113);
  // DMP layer
  p.writeUInt16BE(0x7000 | (length - 115), 115);
  p.writeUInt8(0x02, 117);                              // VECTOR_DMP_SET_PROPERTY
  p.writeUInt8(0xa1, 118);                              // address and data type
  p.writeUInt16BE(0x0000, 119);                         // first property address
  p.writeUInt16BE(0x0001, 121);                         // address increment
  p.writeUInt16BE(data.length + 1, 123);                // property value count, start code included
  p.writeUInt8(0x00, 125);                              // DMX start code
  p.set(data, 126);
  return p;
}

/* ---- patterns: (frame index) -> RGB frame */

function hsv(h: number, s: number, v: number): [number, number, number] {
  const f = (n: number) => {
    const k = (n + h * 6) % 6;
    return Math.round(255 * v * (1 - s * Math.max(0, Math.min(k, 4 - k, 1))));
  };
  return [f(5), f(3), f(1)];
}

/* undefined for an unknown name */
export function makePattern(name: string, width: number, height: number,
                            color: [number, number, number] = [255, 255, 255]): ((frame: number) => Uint8Array) | undefined {
  const pixels = new Uint8Array(width * height * 3);
  const put = (x: number, y: number, [r, g, b]: [number, number, number]) => {
    const i = (y * width + x) * 3;
    pixels[i] = r; pixels[i + 1] = g; pixels[i + 2] = b;
  };
  const universes = Math.ceil((width * height) / LIGHTS_PER_UNIVERSE);
  switch (name) {
    case 'universes':  // each universe its color; a white light runs through every universe at once
      return (frame) => {
        for (let i = 0; i < width * height; i++) {
          const u = Math.floor(i / LIGHTS_PER_UNIVERSE);
          const lit = i % LIGHTS_PER_UNIVERSE === frame % LIGHTS_PER_UNIVERSE;
          put(i % width, Math.floor(i / width), lit ? [255, 255, 255] : hsv(u / universes, 1, u % 2 ? 0.55 : 0.9));
        }
        return pixels;
      };
    case 'gradient':
      return (frame) => {
        for (let y = 0; y < height; y++)
          for (let x = 0; x < width; x++) put(x, y, hsv((x / width + frame / 300) % 1, 1, 0.25 + 0.75 * (y / (height - 1))));
        return pixels;
      };
    case 'grid':  // 8-pixel grid with the corners marked: orientation and panel seams
      return (frame) => {
        for (let y = 0; y < height; y++)
          for (let x = 0; x < width; x++) {
            const line = x % 8 === 0 || y % 8 === 0;
            const seam = x % 64 === 0 || y % 32 === 0;
            put(x, y, seam ? [255, 60, 0] : line ? [40, 120, 40] : [0, 0, 0]);
          }
        for (const [x, y, c] of [[0, 0, [255, 0, 0]], [width - 1, 0, [0, 255, 0]], [0, height - 1, [0, 0, 255]],
                                 [width - 1, height - 1, [255, 255, 255]]] as [number, number, [number, number, number]][])
          for (let dy = -2; dy <= 2; dy++)
            for (let dx = -2; dx <= 2; dx++) {
              const px = x + dx, py = y + dy;
              if (px >= 0 && py >= 0 && px < width && py < height) put(px, py, c);
            }
        const sweep = frame % width;
        for (let y = 0; y < height; y++) put(sweep, y, [255, 255, 255]);
        return pixels;
      };
    case 'plasma':
      return (frame) => {
        const t = frame / 30;
        for (let y = 0; y < height; y++)
          for (let x = 0; x < width; x++) {
            const v = Math.sin(x / 13 + t) + Math.sin(y / 7 - t * 1.3) + Math.sin((x + y) / 19 + t * 0.7) +
                      Math.sin(Math.hypot(x - width / 2, y - height / 2) / 9 - t);
            put(x, y, hsv(((v + 4) / 8 + t / 10) % 1, 0.9, 0.85));
          }
        return pixels;
      };
    case 'solid':  // one color: tells two sources apart at a glance
      return () => {
        for (let i = 0; i < width * height; i++) put(i % width, Math.floor(i / width), color);
        return pixels;
      };
    case 'chase':  // one light after the other in index order: shows the layout, at 170 lights per universe
      return (frame) => {
        pixels.fill(0);
        const n = width * height;
        for (let k = 0; k < 40; k++) {
          const i = (frame * 24 - k * 6 + n * 4) % n;
          put(i % width, Math.floor(i / width), hsv((i / n) % 1, 1, 1 - k / 40));
        }
        return pixels;
      };
    default:
      return undefined;
  }
}
