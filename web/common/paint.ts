/* The drawing operations of the paint feature, as the display reads and draws them
   (components/zilloscope_paint/paint.h, the reference: format, brush, lines, limits). The page encodes its gestures
   with the Writer and draws them at once on its own copy of the canvas with apply(), so that what it shows is what
   the display shows; it draws the batches of the other clients the same way. Both are checked against
   tests/paint/vectors.txt. */

export const Op = { CLEAR: 1, STROKE: 2, SPAN: 3 } as const;

export const MAX_BRUSH = 16;
/* Work of a batch at most, in pixel writes (a brush stamp counts size x size) */
export const MAX_WORK = 32768;
/* A clear's work, whatever the canvas: two at most in a batch (paint.h, kClearWork) */
export const CLEAR_WORK = MAX_WORK / 2;

export type Rgb = [number, number, number];
export type Point = [number, number];

/* An RGB888 canvas, rows from the top, as the display keeps it */
export class Canvas {
  readonly data: Uint8Array;
  constructor(
    readonly width: number,
    readonly height: number,
  ) {
    this.data = new Uint8Array(width * height * 3);
  }
  set(x: number, y: number, [r, g, b]: Rgb): void {
    if (x < 0 || y < 0 || x >= this.width || y >= this.height) return;
    const i = (y * this.width + x) * 3;
    this.data[i] = r;
    this.data[i + 1] = g;
    this.data[i + 2] = b;
  }
  get(x: number, y: number): Rgb {
    if (x < 0 || y < 0 || x >= this.width || y >= this.height) return [0, 0, 0];
    const i = (y * this.width + x) * 3;
    return [this.data[i], this.data[i + 1], this.data[i + 2]];
  }
  clear([r, g, b]: Rgb): void {
    for (let i = 0; i < this.data.length; i += 3) {
      this.data[i] = r;
      this.data[i + 1] = g;
      this.data[i + 2] = b;
    }
  }
}

/* The brush: a disc of size pixels across centred on (x, y), one pixel more to the right and below for an even size */
export function stamp(canvas: Canvas, x: number, y: number, size: number, color: Rgb): void {
  const low = -Math.trunc((size - 1) / 2);
  const limit = size * size - size;
  for (let j = 0; j < size; j++) {
    const uy = 2 * j - (size - 1);
    for (let i = 0; i < size; i++) {
      const ux = 2 * i - (size - 1);
      if (ux * ux + uy * uy <= limit) canvas.set(x + low + i, y + low + j, color);
    }
  }
}

/* The brush on every pixel of the line from (x0, y0) to (x1, y1), both included (Bresenham) */
export function line(canvas: Canvas, x0: number, y0: number, x1: number, y1: number, size: number, color: Rgb): void {
  const dx = Math.abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  const dy = -Math.abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  let err = dx + dy;
  for (;;) {
    stamp(canvas, x0, y0, size, color);
    if (x0 === x1 && y0 === y1) break;
    const e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

const i16 = (bytes: Uint8Array, at: number) => (bytes[at] | (bytes[at + 1] << 8)) << 16 >> 16;
const i8 = (byte: number) => (byte << 24) >> 24;
const rgb = (bytes: Uint8Array, at: number): Rgb => [bytes[at], bytes[at + 1], bytes[at + 2]];

/* Walks a batch, drawing it when a canvas is given: its work, or -1 if invalid or too heavy */
function walk(canvas: Canvas | null, ops: Uint8Array): number {
  let work = 0;
  let at = 0;
  while (at < ops.length) {
    const left = ops.length - at - 1;
    const p = at + 1;
    switch (ops[at]) {
      case Op.CLEAR:
        if (left < 3) return -1;
        work += CLEAR_WORK;
        if (work > MAX_WORK) return -1;
        canvas?.clear(rgb(ops, p));
        at += 4;
        break;
      case Op.STROKE: {
        if (left < 9) return -1;
        const size = ops[p], n = ops[p + 8];
        if (size === 0 || size > MAX_BRUSH || n === 0 || left < 9 + (n - 1) * 2) return -1;
        const color = rgb(ops, p + 1);
        let x = i16(ops, p + 4), y = i16(ops, p + 6);
        const stampWork = size * size;
        if (n === 1) {
          work += stampWork;
          if (canvas) stamp(canvas, x, y, size, color);
        }
        for (let i = 1; i < n; i++) {
          const dx = i8(ops[p + 9 + (i - 1) * 2]), dy = i8(ops[p + 10 + (i - 1) * 2]);
          work += (Math.max(Math.abs(dx), Math.abs(dy)) + 1) * stampWork;
          if (work > MAX_WORK) return -1;
          if (canvas) line(canvas, x, y, x + dx, y + dy, size, color);
          x += dx;
          y += dy;
        }
        at += 10 + (n - 1) * 2;
        break;
      }
      case Op.SPAN: {
        if (left < 5) return -1;
        const n = ops[p + 4];
        if (n === 0 || left < 5 + n * 3) return -1;
        work += n;
        if (canvas) {
          const x = i16(ops, p), y = i16(ops, p + 2);
          for (let i = 0; i < n; i++) canvas.set(x + i, y, rgb(ops, p + 5 + i * 3));
        }
        at += 6 + n * 3;
        break;
      }
      default:
        return -1;
    }
    if (work > MAX_WORK) return -1;
  }
  return work;
}

/* The work of a batch, or -1 if the display would refuse it */
export function measure(ops: Uint8Array): number {
  return walk(null, ops);
}

/* Draws a batch as the display does: false, and nothing drawn, if it would refuse it */
export function apply(canvas: Canvas, ops: Uint8Array): boolean {
  if (measure(ops) < 0) return false;
  walk(canvas, ops);
  return true;
}

/* Encodes operations. Strokes too long or too fast for the format (255 points, deltas of 127) are cut into several
   STROKE operations sharing their end points, a jump through points a + (b - a) * k / steps (toward zero), as the
   display's Writer does. */
export class Writer {
  private out: number[] = [];

  get bytes(): Uint8Array {
    return Uint8Array.from(this.out);
  }
  get length(): number {
    return this.out.length;
  }
  reset(): void {
    this.out = [];
  }

  clear(color: Rgb): void {
    this.out.push(Op.CLEAR, ...color);
  }

  stroke(size: number, color: Rgb, points: Point[]): void {
    if (points.length === 0) return;
    let start = 0;
    for (;;) {
      let end = start + 1;
      while (end < points.length && end - start < 255) {
        const dx = points[end][0] - points[end - 1][0], dy = points[end][1] - points[end - 1][1];
        if (dx < -128 || dx > 127 || dy < -128 || dy > 127) break;
        end++;
      }
      if (end < points.length && end - start === 1) {
        const [a, b] = [points[start], points[end]];
        const steps = Math.trunc(Math.max(Math.abs(b[0] - a[0]), Math.abs(b[1] - a[1])) / 127) + 1;
        const refined: Point[] = [a];
        for (let k = 1; k < steps; k++)
          refined.push([a[0] + Math.trunc(((b[0] - a[0]) * k) / steps), a[1] + Math.trunc(((b[1] - a[1]) * k) / steps)]);
        this.stroke(size, color, [...refined, ...points.slice(end)]);
        return;
      }
      const [x, y] = points[start];
      this.out.push(Op.STROKE, size, ...color, x & 0xff, (x >> 8) & 0xff, y & 0xff, (y >> 8) & 0xff, end - start);
      for (let i = start + 1; i < end; i++)
        this.out.push((points[i][0] - points[i - 1][0]) & 0xff, (points[i][1] - points[i - 1][1]) & 0xff);
      if (end >= points.length) return;
      start = end - 1;
    }
  }

  span(x: number, y: number, colors: Rgb[]): void {
    for (let start = 0; start < colors.length; start += 255) {
      const n = Math.min(255, colors.length - start);
      const sx = x + start;
      this.out.push(Op.SPAN, sx & 0xff, (sx >> 8) & 0xff, y & 0xff, (y >> 8) & 0xff, n);
      for (let i = 0; i < n; i++) this.out.push(...colors[start + i]);
    }
  }
}
