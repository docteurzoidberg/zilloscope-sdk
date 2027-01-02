/* Turns what the page draws (strokes, shapes, filled areas, pixels, whole images) into drawing operations
   (common/paint.ts) that the display accepts: each operation alone within the limits of a batch (work, and the size
   of a message of the web channel), so that the session can group them into batches freely. */
import { Canvas, MAX_WORK, Writer, measure, type Point, type Rgb } from 'zilloscope/common/paint';
import { HEADER, MAX_MESSAGE } from 'zilloscope/common/protocol';

/* The operations of one OPS message: what the channel's header and the batch's seq (u16) leave of a message */
export const MAX_BATCH = MAX_MESSAGE - HEADER - 2;

const bytesOf = (write: (w: Writer) => void): Uint8Array => {
  const w = new Writer();
  write(w);
  return w.bytes;
};

/* A stroke of the brush through the points, as operations: long segments cut into shorter ones (a segment's work is
   (length + 1) x size x size), then the points split between operations sharing their end points */
export function strokeOps(size: number, color: Rgb, points: Point[]): Uint8Array[] {
  if (points.length === 0) return [];
  const stampWork = size * size;
  const maxStep = Math.max(1, Math.min(127, Math.floor(MAX_WORK / stampWork) - 1));
  const dense: Point[] = [points[0]];
  for (let i = 1; i < points.length; i++) {
    const [a, b] = [dense[dense.length - 1], points[i]];
    const length = Math.max(Math.abs(b[0] - a[0]), Math.abs(b[1] - a[1]));
    if (length === 0) continue;
    const steps = Math.ceil(length / maxStep);
    for (let k = 1; k <= steps; k++)
      dense.push([a[0] + Math.trunc(((b[0] - a[0]) * k) / steps), a[1] + Math.trunc(((b[1] - a[1]) * k) / steps)]);
  }
  if (dense.length === 1) return [bytesOf((w) => w.stroke(size, color, dense))];

  const ops: Uint8Array[] = [];
  const maxPoints = Math.min(255, Math.floor((MAX_BATCH - 10) / 2) + 1);
  let start = 0;
  while (start < dense.length - 1) {
    let end = start + 1;
    let work = segmentWork(dense[start], dense[end], stampWork);
    while (end + 1 < dense.length && end + 1 - start < maxPoints) {
      const more = segmentWork(dense[end], dense[end + 1], stampWork);
      if (work + more > MAX_WORK) break;
      work += more;
      end++;
    }
    ops.push(bytesOf((w) => w.stroke(size, color, dense.slice(start, end + 1))));
    start = end;
  }
  return ops;
}

function segmentWork(a: Point, b: Point, stampWork: number): number {
  return (Math.max(Math.abs(b[0] - a[0]), Math.abs(b[1] - a[1])) + 1) * stampWork;
}

/* A run of pixels of one row, x0 to x1 included */
export type Run = [y: number, x0: number, x1: number];

/* Filled areas of one colour (a filled shape, a flood fill), row by row: a one-pixel stroke per run */
export function runOps(color: Rgb, runs: Run[]): Uint8Array[] {
  return runs.flatMap(([y, x0, x1]) => strokeOps(1, color, x0 === x1 ? [[x0, y]] : [[x0, y], [x1, y]]));
}

/* Sets some pixels of the canvas (undo, redo, an image): SPAN operations along each row, a short gap between two
   pixels to set sent with its current colour rather than starting another operation (6 bytes of header against 3
   per pixel) */
export function pixelOps(canvas: Canvas, pixels: Map<number, Rgb>): Uint8Array[] {
  const ops: Uint8Array[] = [];
  const indexes = [...pixels.keys()].sort((a, b) => a - b);
  let i = 0;
  while (i < indexes.length) {
    const y = Math.floor(indexes[i] / canvas.width);
    const x0 = indexes[i] % canvas.width;
    let x1 = x0;
    let j = i + 1;
    while (j < indexes.length && Math.floor(indexes[j] / canvas.width) === y && indexes[j] % canvas.width - x1 <= 3
      && indexes[j] % canvas.width - x0 < 255) {
      x1 = indexes[j] % canvas.width;
      j++;
    }
    const colors: Rgb[] = [];
    for (let x = x0; x <= x1; x++) colors.push(pixels.get(y * canvas.width + x) ?? canvas.get(x, y));
    ops.push(bytesOf((w) => w.span(x0, y, colors)));
    i = j;
  }
  return ops;
}

/* Shows a whole image (RGB, the canvas's size) on a canvas: the pixels that differ, or a clear to the image's most
   common colour then the pixels of other colours, whichever is shorter */
export function imageOps(canvas: Canvas, image: Uint8Array): Uint8Array[] {
  const diff = new Map<number, Rgb>();
  const counts = new Map<number, number>();
  for (let i = 0; i < canvas.width * canvas.height; i++) {
    const rgb: Rgb = [image[i * 3], image[i * 3 + 1], image[i * 3 + 2]];
    const key = (rgb[0] << 16) | (rgb[1] << 8) | rgb[2];
    counts.set(key, (counts.get(key) ?? 0) + 1);
    const at = i * 3;
    if (canvas.data[at] !== rgb[0] || canvas.data[at + 1] !== rgb[1] || canvas.data[at + 2] !== rgb[2]) diff.set(i, rgb);
  }
  const byDiff = pixelOps(canvas, diff);

  const [common] = [...counts.entries()].reduce((best, entry) => (entry[1] > best[1] ? entry : best), [0, -1]);
  const background: Rgb = [common >> 16, (common >> 8) & 0xff, common & 0xff];
  const cleared = new Canvas(canvas.width, canvas.height);
  cleared.clear(background);
  const others = new Map<number, Rgb>();
  for (let i = 0; i < canvas.width * canvas.height; i++) {
    const key = (image[i * 3] << 16) | (image[i * 3 + 1] << 8) | image[i * 3 + 2];
    if (key !== common) others.set(i, [image[i * 3], image[i * 3 + 1], image[i * 3 + 2]]);
  }
  const byClear = [bytesOf((w) => w.clear(background)), ...pixelOps(cleared, others)];

  const size = (ops: Uint8Array[]) => ops.reduce((sum, op) => sum + op.length, 0);
  return size(byClear) < size(byDiff) ? byClear : byDiff;
}

/* Groups operations into batches, in order: each batch within a message and the work limit */
export function batches(ops: Uint8Array[]): Uint8Array[][] {
  const out: Uint8Array[][] = [];
  let current: Uint8Array[] = [];
  let bytes = 0;
  let work = 0;
  for (const op of ops) {
    const opWork = measure(op);
    if (current.length && (bytes + op.length > MAX_BATCH || work + opWork > MAX_WORK)) {
      out.push(current);
      current = [];
      bytes = 0;
      work = 0;
    }
    current.push(op);
    bytes += op.length;
    work += opWork;
  }
  if (current.length) out.push(current);
  return out;
}

export function concat(parts: Uint8Array[]): Uint8Array {
  const out = new Uint8Array(parts.reduce((sum, p) => sum + p.length, 0));
  let at = 0;
  for (const p of parts) {
    out.set(p, at);
    at += p.length;
  }
  return out;
}
