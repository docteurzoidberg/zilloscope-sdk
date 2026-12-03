/* Tests of the page's paint operations (common/paint.ts) against the vectors shared with the display's C++
   (tests/paint/vectors.txt), and the bytes a gesture costs. Run by `npm test`. */
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

import { apply, Canvas, measure, type Point, type Rgb, Writer, line } from './paint';

const VECTORS = new URL('../../tests/paint/vectors.txt', import.meta.url);

function crc32(data: Uint8Array): number {
  let crc = 0xffffffff;
  for (const byte of data) {
    crc ^= byte;
    for (let k = 0; k < 8; k++) crc = (crc >>> 1) ^ (0xedb88320 & -(crc & 1));
  }
  return (crc ^ 0xffffffff) >>> 0;
}

const hex = (bytes: Uint8Array) => Array.from(bytes, (b) => b.toString(16).padStart(2, '0')).join('');
const color = (text: string): Rgb => {
  const v = parseInt(text, 16);
  return [(v >> 16) & 255, (v >> 8) & 255, v & 255];
};

/* Draws a writer's operations one by one, as the C++ test does (a scenario may exceed one batch's work) */
function applyEach(canvas: Canvas, bytes: Uint8Array): boolean {
  let at = 0, ok = true;
  while (at < bytes.length) {
    const length = bytes[at] === 1 ? 4 : bytes[at] === 2 ? 10 + (bytes[at + 9] - 1) * 2 : 6 + bytes[at + 5] * 3;
    ok = apply(canvas, bytes.subarray(at, at + length)) && ok;
    at += length;
  }
  return ok;
}

test('shared vectors: same bytes and same pixels as the display', () => {
  let scenario: { name: string; canvas: Canvas; writer: Writer } | null = null;
  let checked = 0;
  for (const raw of readFileSync(VECTORS, 'utf8').split('\n')) {
    const [word, ...args] = raw.trim().split(/\s+/);
    if (!word || word.startsWith('#')) continue;
    if (word === 'scenario') {
      scenario = { name: args[0], canvas: new Canvas(+args[1], +args[2]), writer: new Writer() };
    } else if (!scenario) {
      continue;
    } else if (word === 'clear') {
      scenario.writer.clear(color(args[0]));
    } else if (word === 'stroke') {
      const points = args.slice(2).map((p) => p.split(',').map(Number) as Point);
      scenario.writer.stroke(+args[0], color(args[1]), points);
    } else if (word === 'span') {
      scenario.writer.span(+args[0], +args[1], args.slice(2).map(color));
    } else if (word === 'expect') {
      const bytes: Uint8Array = scenario.writer.bytes;
      assert.equal(hex(bytes), args[0], `${scenario.name}: bytes`);
      assert.ok(applyEach(scenario.canvas, bytes), `${scenario.name}: every operation valid`);
      assert.equal(crc32(scenario.canvas.data).toString(16).padStart(8, '0'), args[1], `${scenario.name}: pixels`);
      checked++;
    }
  }
  assert.ok(checked >= 7, `${checked} scenarios`);
});

test('a stroke cut anywhere draws the same pixels', () => {
  const points: Point[] = [[2, 3], [9, 5], [12, 14], [4, 20], [30, 22], [33, 1], [20, 8]];
  for (const size of [1, 2, 3, 6]) {
    const whole = new Canvas(35, 25);
    const w = new Writer();
    w.stroke(size, [200, 100, 50], points);
    assert.ok(apply(whole, w.bytes));
    for (let mask = 0; mask < 1 << (points.length - 2); mask++) {
      const pieces = new Canvas(35, 25);
      let piece: Point[] = [points[0]];
      for (let i = 1; i < points.length; i++) {
        piece.push(points[i]);
        if (i === points.length - 1 || mask & (1 << (i - 1))) {
          const one = new Writer();
          one.stroke(size, [200, 100, 50], piece);
          apply(pieces, one.bytes);
          piece = [points[i]];
        }
      }
      assert.deepEqual(pieces.data, whole.data, `size ${size}, cuts ${mask}`);
    }
  }
});

test('refused batches draw nothing', () => {
  const canvas = new Canvas(35, 25);
  for (const bytes of [[9], [1, 255, 0], [2, 0, 255, 0, 0, 1, 0, 1, 0, 1], [2, 17, 255, 0, 0, 1, 0, 1, 0, 1],
    [2, 1, 255, 0, 0, 1, 0, 1, 0, 0], [3, 0, 0, 0, 0, 0], [2, 1, 255, 0, 0, 1, 0, 1, 0, 1, 7]]) {
    assert.equal(measure(Uint8Array.from(bytes)), -1, `[${bytes}]`);
    assert.equal(apply(canvas, Uint8Array.from(bytes)), false);
  }
  assert.ok(canvas.data.every((v) => v === 0));
  assert.equal(measure(Uint8Array.from([2, 16, 255, 0, 0, 0, 0, 0, 0, 2, 127, 0])), 32768);
  assert.equal(measure(Uint8Array.from([1, 1, 2, 3, 1, 4, 5, 6])), 32768, 'two clears: half the limit each');
  assert.equal(measure(Uint8Array.from([1, 1, 2, 3, 1, 4, 5, 6, 1, 7, 8, 9])), -1, 'three clears');
});

/* The W2 bench's gesture (PLAN-WEB: 15 strokes at 60 pointer events per second over 35 x 25), one batch per frame:
   the bytes sent, against the bench's format (5 bytes per pixel changed), with a brush of 1 and of 4 */
test('bytes per stroke', (t) => {
  const rng = (seed: number) => () => {
    seed |= 0; seed = (seed + 0x6d2b79f5) | 0;
    let v = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    v = (v + Math.imul(v ^ (v >>> 7), 61 | v)) ^ v;
    return ((v ^ (v >>> 14)) >>> 0) / 4294967296;
  };
  for (const size of [1, 4]) {
    const r = rng(1);
    let batches = 0, bytes = 0, old = 0;
    const device = new Canvas(35, 25), reference = new Canvas(35, 25);
    for (let s = 0; s < 15; s++) {
      const p = (): Point => [r() * 35, r() * 25];
      const [a, b, c] = [p(), p(), p()];
      const duration = 400 + r() * 1100;
      const rgb: Rgb = [Math.floor(r() * 256), Math.floor(r() * 256), Math.floor(r() * 256)];
      let last: Point | null = null;
      for (let k = 0; k * 16.67 <= duration; k++) {
        const u = (k * 16.67) / duration;
        const x = Math.floor((1 - u) ** 2 * a[0] + 2 * (1 - u) * u * b[0] + u * u * c[0]);
        const y = Math.floor((1 - u) ** 2 * a[1] + 2 * (1 - u) * u * b[1] + u * u * c[1]);
        if (last && last[0] === x && last[1] === y) continue;
        const w = new Writer();
        w.stroke(size, rgb, last ? [last, [x, y]] : [[x, y]]);
        const before = device.data.slice();
        assert.ok(apply(device, w.bytes));
        line(reference, last ? last[0] : x, last ? last[1] : y, x, y, size, rgb);
        let changed = 0;
        for (let i = 0; i < before.length; i += 3)
          if (before[i] !== device.data[i] || before[i + 1] !== device.data[i + 1] || before[i + 2] !== device.data[i + 2])
            changed++;
        batches++;
        bytes += 4 + w.length; // + version, type and a 2-byte sequence number
        old += 4 + changed * 5;
        last = [x, y];
      }
    }
    assert.deepEqual(device.data, reference.data);
    t.diagnostic(`brush ${size}: ${batches} batches, ${bytes} bytes (${(bytes / batches).toFixed(1)} per batch); ` +
      `bench format ${old} bytes (${(old / batches).toFixed(1)} per batch)`);
  }
});
