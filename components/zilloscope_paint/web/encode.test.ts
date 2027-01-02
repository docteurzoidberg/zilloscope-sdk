/* The page's encoding of its tools: every operation within the display's limits, and the pixels it draws those
   the tool means (on a canvas drawn the way the display draws, common/paint.ts). */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { Canvas, Op, apply, line, measure, stamp, type Point, type Rgb } from 'zilloscope/common/paint';
import { MAX_MESSAGE, frame } from '../../../web/embed/src/channel';
import { MAX_BATCH, batches, concat, imageOps, pixelOps, runOps, strokeOps } from './encode';
import { Type } from './session';
import { ellipsePoints, ellipseRuns, floodRuns, rectPoints, rectRuns } from './shapes';

const W = 192, H = 64;
const RED: Rgb = [248, 56, 0];

function valid(ops: Uint8Array[]): void {
  for (const op of ops) {
    assert.ok(op.length <= MAX_BATCH, `op of ${op.length} bytes`);
    assert.ok(measure(op) >= 0, 'op refused');
  }
  for (const batch of batches(ops)) {
    const bytes = concat(batch);
    assert.ok(bytes.length <= MAX_BATCH);
    assert.ok(measure(bytes) >= 0, 'batch refused');
    // The message the session sends: the channel's header, the batch's seq, the operations
    const message = frame(Type.OPS, new Uint8Array(2 + bytes.length), 255);
    assert.ok(message.length <= MAX_MESSAGE, `a message of ${message.length} bytes`);
  }
}

function drawn(ops: Uint8Array[], canvas = new Canvas(W, H)): Canvas {
  for (const op of ops) assert.ok(apply(canvas, op));
  return canvas;
}

/* Every lit pixel of a is lit in b or next to a lit pixel of b */
function within(a: Canvas, b: Canvas): boolean {
  const lit = (c: Canvas, x: number, y: number) => x >= 0 && y >= 0 && x < W && y < H && c.get(x, y).some((v) => v);
  for (let y = 0; y < H; y++)
    for (let x = 0; x < W; x++) {
      if (!lit(a, x, y)) continue;
      let near = false;
      for (let dy = -1; dy <= 1 && !near; dy++) for (let dx = -1; dx <= 1 && !near; dx++) near = lit(b, x + dx, y + dy);
      if (!near) return false;
    }
  return true;
}

let seed = 12345;
const random = (n: number) => ((seed = (seed * 1103515245 + 12345) >>> 0) >>> 8) % n;

test('a stroke draws the brush along its points, whatever its length and size', () => {
  for (const size of [1, 2, 5, 16]) {
    const points: Point[] = [[0, 0], [191, 63], [0, 63], [100, 1], [100, 1], [3, 30]];
    const ops = strokeOps(size, RED, points);
    valid(ops);
    // The same pixels as the brush on each segment, cut where the encoder cut it
    const reference = new Canvas(W, H);
    for (let i = 1; i < points.length; i++) line(reference, ...points[i - 1], ...points[i], size, RED);
    // Long segments are cut into shorter lines: a pixel may move by one at the cuts, never more
    const ours = drawn(ops);
    assert.ok(within(ours, reference) && within(reference, ours), `size ${size}: pixels further than one from the line`);
  }
});

test('a short stroke is one operation, drawn exactly as the display draws it', () => {
  const points: Point[] = [[10, 10], [12, 11], [15, 15], [9, 20]];
  const ops = strokeOps(3, RED, points);
  assert.equal(ops.length, 1);
  const reference = new Canvas(W, H);
  for (let i = 1; i < points.length; i++) line(reference, ...points[i - 1], ...points[i], 3, RED);
  assert.deepEqual(drawn(ops).data, reference.data);
  const dot = new Canvas(W, H);
  stamp(dot, 5, 5, 4, RED);
  assert.deepEqual(drawn(strokeOps(4, RED, [[5, 5]])).data, dot.data);
});

test('a long stroke of a big brush is cut into several operations', () => {
  const points: Point[] = [];
  for (let i = 0; i < 2000; i++) points.push([random(W), random(H)]);
  const ops = strokeOps(16, RED, points);
  assert.ok(ops.length > 10);
  valid(ops);
});

test('pixels set exactly, the others left as they are', () => {
  const canvas = new Canvas(W, H);
  for (let i = 0; i < canvas.data.length; i++) canvas.data[i] = random(256);
  const before = canvas.data.slice();
  const pixels = new Map<number, Rgb>();
  for (let k = 0; k < 900; k++) pixels.set(random(W * H), [random(256), random(256), random(256)]);
  const ops = pixelOps(canvas, pixels);
  valid(ops);
  drawn(ops, canvas);
  for (let i = 0; i < W * H; i++) {
    const want = pixels.get(i) ?? [before[i * 3], before[i * 3 + 1], before[i * 3 + 2]];
    assert.deepEqual(canvas.get(i % W, Math.floor(i / W)), want);
  }
});

test('a whole image shown as it is, by the shorter way', () => {
  for (const kind of ['photo', 'drawing']) {
    const image = new Uint8Array(W * H * 3);
    for (let i = 0; i < W * H; i++) {
      const rgb = kind === 'photo' ? [random(256), random(256), random(256)] : random(10) === 0 ? RED : [0, 0, 0];
      image.set(rgb, i * 3);
    }
    const canvas = new Canvas(W, H);
    canvas.clear([0, 0, 255]);
    const ops = imageOps(canvas, image);
    valid(ops);
    assert.deepEqual(drawn(ops, canvas).data, image);
    if (kind === 'drawing') assert.equal(ops[0][0], Op.CLEAR, 'a clear to black, then the red pixels');
  }
});

test('filled shapes and outlines', () => {
  const rect = drawn(runOps(RED, rectRuns([30, 20], [10, 5])));
  let lit = 0;
  for (let i = 0; i < W * H; i++) if (rect.data[i * 3]) lit++;
  assert.equal(lit, 21 * 16);
  assert.deepEqual(rectPoints([1, 2], [5, 6]), [[1, 2], [5, 2], [5, 6], [1, 6], [1, 2]]);

  const points = ellipsePoints([10, 10], [60, 40]);
  for (let i = 1; i < points.length; i++) {
    const [a, b] = [points[i - 1], points[i]];
    assert.ok(Math.max(Math.abs(a[0] - b[0]), Math.abs(a[1] - b[1])) <= 1, 'outline points one pixel apart');
  }
  const runs = ellipseRuns([10, 10], [60, 40]);
  assert.equal(runs.length, 31);
  for (const [y, x0, x1] of runs) assert.equal(x0 - 10, 60 - x1, `row ${y} symmetric`);
});

test('the fill takes the area of one colour, up to its edges', () => {
  const canvas = new Canvas(W, H);
  const ring = drawn(strokeOps(2, RED, ellipsePoints([50, 5], [150, 60])), canvas);
  const runs = floodRuns(ring, 100, 30);
  const filled = drawn(runOps([0, 255, 0], runs), ring);
  assert.deepEqual(filled.get(100, 30), [0, 255, 0]);
  assert.deepEqual(filled.get(0, 0), [0, 0, 0], 'outside the ring untouched');
  assert.deepEqual(filled.get(50, 32), RED, 'the ring untouched');
  assert.deepEqual(floodRuns(filled, 100, 30).length > 0, true);
  assert.equal(floodRuns(filled, 300, 30).length, 0);
});

test('imported images of every kind fit the messages of the channel', () => {
  // Photos, drawings of few colours, sparse pixels: batches of every length, up to the full one
  for (const [width, height] of [[35, 25], [64, 32]]) {
    for (let k = 0; k < 200; k++) {
      const image = new Uint8Array(width * height * 3);
      const colours = 2 + random(6);
      const palette = Array.from({ length: colours }, () => [random(256), random(256), random(256)]);
      for (let i = 0; i < width * height; i++) {
        const rgb = k % 3 === 0 ? [random(256), random(256), random(256)]
          : k % 3 === 1 ? palette[random(colours)] : random(1 + (k % 7)) === 0 ? palette[0] : [0, 0, 0];
        image.set(rgb, i * 3);
      }
      const canvas = new Canvas(width, height);
      const ops = imageOps(canvas, image);
      for (const batch of batches(ops)) {
        const message = frame(Type.OPS, new Uint8Array(2 + concat(batch).length), 1);
        assert.ok(message.length <= MAX_MESSAGE, `${width} x ${height}, image ${k}: a message of ${message.length} bytes`);
      }
      for (const op of ops) apply(canvas, op);
      assert.deepEqual(canvas.data, image);
    }
  }
});

test('the channel refuses to frame a message longer than the display reads', () => {
  assert.equal(frame(Type.OPS, new Uint8Array(MAX_MESSAGE - 3)).length, MAX_MESSAGE);
  assert.throws(() => frame(Type.OPS, new Uint8Array(MAX_MESSAGE - 2)), RangeError);
});
