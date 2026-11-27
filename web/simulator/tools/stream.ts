/* Streams E1.31 (sACN) to a zilloscope display (device or simulator): test patterns, or a GIF / video file read by ffmpeg.

   npx tsx simulator/tools/stream.ts pattern universes          # one color per universe: checks the 73 universes
   npx tsx simulator/tools/stream.ts pattern plasma --fps 30
   npx tsx simulator/tools/stream.ts file clip.gif --host 192.0.2.50
   npx tsx simulator/tools/stream.ts file clip.mp4 --multicast --sim-start
   npx tsx simulator/tools/stream.ts pattern solid --color ff0000 --priority 150 --source-name alert

   Two sources at once (to check source arbitration): run two instances with different --priority, or with the
   same priority and chosen --cid values (the lowest CID wins at equal priority, ANSI E1.31-2025 section 6.2.3.3).

   Options:
     --host <ip>        unicast destination (default 127.0.0.1: the simulator on this PC)
     --port <n>         destination port (default 5568; the relay under Docker: 5569)
     --multicast        send each universe to 239.255.<hi>.<lo> instead
     --universe <n>     first universe (default 1, as the YAML)
     --fps <n>          frames per second (default 30)
     --width / --height matrix size (default 192 x 64)
     --duration <s>     stop after this many seconds (default: endless, Ctrl+C)
     --sim-start        ask the simulator (ws://localhost:8770/ws) to hold its stream mode first (start_stream;
                        not needed: the stream mode starts by itself with the first frame)
     --priority <n>     sACN priority, 0 to 200 (default 100)
     --source-name <s>  source name in the packets (default zilloscope-stream)
     --cid <hex>        CID as 32 hex digits, dashes allowed (default: a random one per run)
     --preview          set the Preview_Data option: a conforming receiver does not show these packets
     --no-terminate     stop without the three Stream_Terminated packets (the receiver then waits 2.5 s)
     --stale <n>        every n frames, also send each universe a black packet with an older sequence number:
                        a receiver that checks sequence numbers discards it (no black flash)
     --color <rrggbb>   color of the solid pattern (default ffffff)

   Patterns: universes, gradient, grid, plasma, chase, solid.
   Frames are laid out as the device expects them: light index = y * width + x, 170 RGB lights per universe. */
import { spawn } from 'node:child_process';
import { randomBytes } from 'node:crypto';
import { createSocket } from 'node:dgram';

const E131_PORT = 5568;
const LIGHTS_PER_UNIVERSE = 170;

interface Options {
  host: string;
  port: number;
  multicast: boolean;
  universe: number;
  fps: number;
  width: number;
  height: number;
  duration: number;
  simStart: boolean;
  priority: number;
  sourceName: string;
  cid: Buffer;
  preview: boolean;
  terminate: boolean;
  stale: number;
  color: [number, number, number];
}

function parseCid(text: string): Buffer {
  const hex = text.replace(/-/g, '');
  if (!/^[0-9a-fA-F]{32}$/.test(hex)) {
    console.error(`--cid needs 32 hex digits: ${text}`);
    process.exit(2);
  }
  return Buffer.from(hex, 'hex');
}

function parseColor(text: string): [number, number, number] {
  if (!/^[0-9a-fA-F]{6}$/.test(text)) {
    console.error(`--color needs rrggbb: ${text}`);
    process.exit(2);
  }
  const n = parseInt(text, 16);
  return [(n >> 16) & 255, (n >> 8) & 255, n & 255];
}

function parseArgs(argv: string[]): { source: string; arg: string; options: Options } {
  const options: Options = { host: '127.0.0.1', port: E131_PORT, multicast: false, universe: 1, fps: 30, width: 192, height: 64,
                             duration: 0, simStart: false, priority: 100, sourceName: 'zilloscope-stream',
                             cid: randomBytes(16), preview: false, terminate: true, stale: 0, color: [255, 255, 255] };
  const positional: string[] = [];
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    const next = () => argv[++i];
    if (a === '--host') options.host = next();
    else if (a === '--port') options.port = Number(next());
    else if (a === '--multicast') options.multicast = true;
    else if (a === '--universe') options.universe = Number(next());
    else if (a === '--fps') options.fps = Number(next());
    else if (a === '--width') options.width = Number(next());
    else if (a === '--height') options.height = Number(next());
    else if (a === '--duration') options.duration = Number(next());
    else if (a === '--sim-start') options.simStart = true;
    else if (a === '--priority') options.priority = Number(next());
    else if (a === '--source-name') options.sourceName = next();
    else if (a === '--cid') options.cid = parseCid(next());
    else if (a === '--preview') options.preview = true;
    else if (a === '--no-terminate') options.terminate = false;
    else if (a === '--stale') options.stale = Number(next());
    else if (a === '--color') options.color = parseColor(next());
    else positional.push(a);
  }
  if (positional.length < 2) {
    console.error('usage: stream.ts pattern <universes|gradient|grid|plasma|chase|solid> | file <path> [options]');
    process.exit(2);
  }
  if (!Number.isInteger(options.priority) || options.priority < 0 || options.priority > 200) {
    console.error('--priority must be an integer from 0 to 200');
    process.exit(2);
  }
  return { source: positional[0], arg: positional[1], options };
}

/* ---- E1.31 packets (ANSI E1.31-2025 data packet, same layout since 2009) */

const PREVIEW_DATA = 0x80;       // options bit 7 (section 6.2.6)
const STREAM_TERMINATED = 0x40;  // options bit 6

interface Header { cid: Buffer; sourceName: string; priority: number }

function e131Packet(header: Header, universe: number, sequence: number, options: number, data: Uint8Array): Buffer {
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
  p.write(header.sourceName.slice(0, 63), 44, 'utf8');  // null-terminated: the buffer is zeroed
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

function makePattern(name: string, width: number, height: number,
                     color: [number, number, number]): (frame: number) => Uint8Array {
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
      console.error(`unknown pattern: ${name}`);
      process.exit(2);
  }
}

/* ---- file: ffmpeg decodes, scales to the matrix and paces nothing (we pace) */

function fileFrames(path: string, options: Options): { next(): Uint8Array | undefined; stop(): void } {
  const size = options.width * options.height * 3;
  const ffmpeg = spawn('ffmpeg', ['-v', 'error', '-stream_loop', '-1', '-i', path,
    '-vf', `fps=${options.fps},scale=${options.width}:${options.height}:force_original_aspect_ratio=decrease:flags=area,` +
           `pad=${options.width}:${options.height}:(ow-iw)/2:(oh-ih)/2`,
    '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], { stdio: ['ignore', 'pipe', 'inherit'] });
  const frames: Uint8Array[] = [];
  let partial = Buffer.alloc(0);
  ffmpeg.stdout.on('data', (chunk: Buffer) => {
    partial = Buffer.concat([partial, chunk]);
    while (partial.length >= size) {
      frames.push(new Uint8Array(partial.subarray(0, size)));
      partial = partial.subarray(size);
    }
    if (frames.length > options.fps * 2) ffmpeg.stdout.pause();  // keep ~2 s ahead
  });
  ffmpeg.on('exit', (code) => {
    if (code) {
      console.error(`ffmpeg exited with ${code}`);
      process.exit(1);
    }
  });
  let last: Uint8Array | undefined;
  return {
    next() {
      const frame = frames.shift();
      if (frames.length < options.fps) ffmpeg.stdout.resume();
      if (frame) last = frame;
      return last;
    },
    stop() { ffmpeg.kill(); },
  };
}

/* ---- main */

async function simStart(): Promise<void> {
  const ws = new WebSocket('ws://localhost:8770/ws');
  await new Promise<void>((resolve, reject) => {
    ws.onopen = () => { ws.send(JSON.stringify({ t: 'service', name: 'start_stream', args: {} })); resolve(); };
    ws.onerror = () => reject(new Error('simulator not reachable on ws://localhost:8770/ws'));
  });
  setTimeout(() => ws.close(), 200);
}

const { source, arg, options } = parseArgs(process.argv.slice(2));
const universes = Math.ceil((options.width * options.height) / LIGHTS_PER_UNIVERSE);
const socket = createSocket('udp4');
if (options.simStart) await simStart();

let frame = 0;
const sequences = new Uint8Array(universes);
const pattern = source === 'pattern' ? makePattern(arg, options.width, options.height, options.color) : undefined;
const header: Header = { cid: options.cid, sourceName: options.sourceName, priority: options.priority };
const frameOptions = options.preview ? PREVIEW_DATA : 0;
const file = source === 'file' ? fileFrames(arg, options) : undefined;
const started = Date.now();
let sent = 0;

console.log(`E1.31 → ${options.multicast ? 'multicast 239.255.x.y' : options.host}:${options.port}, universes ` +
            `${options.universe}-${options.universe + universes - 1}, ${options.width}x${options.height} at ${options.fps} fps`);
console.log(`source "${options.sourceName}", priority ${options.priority}, CID ${options.cid.toString('hex')}` +
            `${options.preview ? ', preview data' : ''}`);

const hostOf = (universe: number) => options.multicast ? `239.255.${(universe >> 8) & 255}.${universe & 255}` : options.host;
const send = (packet: Buffer, universe: number) =>
  new Promise<void>((resolve) => socket.send(packet, options.port, hostOf(universe), () => resolve()));
const black = new Uint8Array(LIGHTS_PER_UNIVERSE * 3);
let stopping = false;

/* Stream_Terminated: three packets per universe (section 6.2.6), then close. They carry the last frame: a conforming
   receiver ignores their values, and a receiver that does not check the option keeps showing that frame. */
let lastPixels: Uint8Array | undefined;
const universeData = (pixels: Uint8Array, u: number) =>
  pixels.subarray(u * LIGHTS_PER_UNIVERSE * 3, Math.min(pixels.length, (u + 1) * LIGHTS_PER_UNIVERSE * 3));
async function stop(code: number): Promise<never> {
  if (!stopping) {
    stopping = true;
    clearInterval(timer);
    file?.stop();
    if (options.terminate) {
      for (let round = 0; round < 3; round++)
        await Promise.all(Array.from({ length: universes }, (_, u) => {
          const universe = options.universe + u;
          const data = lastPixels ? universeData(lastPixels, u) : black;
          return send(e131Packet(header, universe, sequences[u]++, frameOptions | STREAM_TERMINATED, data), universe);
        }));
      console.log('sent the stream terminated packets');
    }
    socket.close();
  }
  process.exit(code);
}

const timer = setInterval(() => {
  const pixels = pattern ? pattern(frame) : file!.next();
  frame++;
  if (!pixels || stopping) return;
  lastPixels = pixels;
  for (let u = 0; u < universes; u++) {
    const universe = options.universe + u;
    const data = universeData(pixels, u);
    void send(e131Packet(header, universe, sequences[u]++, frameOptions, data), universe);
    sent++;
    if (options.stale && frame % options.stale === 0) {
      // Out of sequence: 5 behind the packet just sent, inside the -20 window of section 6.7.2.
      void send(e131Packet(header, universe, (sequences[u] - 6) & 0xff, frameOptions, black.subarray(0, data.length)), universe);
      sent++;
    }
  }
  if (frame % (options.fps * 5) === 0)
    console.log(`${frame} frames, ${sent} packets, ${(frame / ((Date.now() - started) / 1000)).toFixed(1)} fps`);
  if (options.duration && Date.now() - started >= options.duration * 1000) void stop(0);
}, 1000 / options.fps);

process.on('SIGINT', () => void stop(0));
process.on('SIGTERM', () => void stop(0));
