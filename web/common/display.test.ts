/* The LED look drawn on a canvas (display.ts), with stand-in canvases that record what is drawn on them: a frame
   drawn again only when something changed, the costly blur only on the small glow layer */
import assert from 'node:assert/strict';
import { before, test } from 'node:test';

import type { LedDisplay as Display } from './display';

/* A 2D context that records its drawing calls (with the filter in force) */
class Context {
  readonly calls: string[] = [];
  filter = 'none';
  fillStyle: unknown = '';
  globalCompositeOperation = 'source-over';
  globalAlpha = 1;
  imageSmoothingEnabled = true;
  constructor(readonly canvas: Canvas) {}
  createImageData(w: number, h: number) { return { data: new Uint8ClampedArray(w * h * 4), width: w, height: h }; }
  putImageData() { this.calls.push('put'); }
  drawImage(source: Canvas) { this.calls.push(`image ${source.width}x${source.height} filter=${this.filter}`); }
  fillRect() { this.calls.push('fill'); }
  createPattern() { return {}; }
  createLinearGradient() { return { addColorStop() {} }; }
  beginPath() {}
  roundRect() {}
  arc() {}
  fill() {}
  save() {}
  restore() { this.filter = 'none'; }
}

class Canvas {
  width = 0;
  height = 0;
  readonly context = new Context(this);
  getContext() { return this.context; }
}

let LedDisplay: typeof Display;
let resolveLook: typeof import('./display').resolveLook;
before(async () => {
  Object.defineProperty(globalThis, 'document', { value: { createElement: () => new Canvas() }, configurable: true });
  ({ LedDisplay, resolveLook } = await import('./display'));
});

function setup(look = {}) {
  const canvas = new Canvas();
  const display = new LedDisplay(canvas as unknown as HTMLCanvasElement, 4, 2, look);
  const calls = canvas.context.calls;
  return { display, calls, drawn: () => calls.splice(0).length > 0 };
}

const frame = (value: number) => new Uint8Array(4 * 2 * 3).fill(value);

test('a frame equal to the last one is not drawn again', () => {
  const { display, drawn } = setup();
  assert.equal(display.draw(frame(9)), true);
  assert.ok(drawn());
  assert.equal(display.draw(frame(9)), false);
  assert.ok(!drawn(), 'nothing drawn on the canvas');
  assert.equal(display.draw(frame(10)), true, 'another frame');
});

test('the same frame drawn again when the look, the raw view or the display off changes it', () => {
  const { display, drawn } = setup();
  display.draw(frame(9));
  drawn();
  display.setBrightness(120);
  assert.equal(display.draw(frame(9)), false, 'a brightness above 0 does not change the drawing');
  display.setBrightness(0);
  assert.equal(display.draw(frame(9)), true, 'off: black');
  display.raw = true;
  assert.equal(display.draw(frame(9)), true, 'raw');
  display.raw = true;
  assert.equal(display.draw(frame(9)), false);
  display.setLook({ glow: 0.2 });
  assert.equal(display.draw(frame(9)), true, 'another look');
});

test('the glow blurred on its small layer only; the smoked acrylic drawn from its layer', () => {
  const { display, calls } = setup({ preset: 'panel' });
  display.draw(frame(200));
  const blurred = calls.filter((c) => c.startsWith('image') && !c.endsWith('filter=none'));
  assert.deepEqual(blurred, [], 'no filter on the display canvas');
  assert.deepEqual(calls.filter((c) => c.startsWith('image')), [
    'image 4x2 filter=none',    // the LEDs, scaled up
    'image 12x6 filter=none',   // the glow layer (3 pixels per LED), scaled up
    'image 48x24 filter=none',  // the smoke layer, the display's size
  ]);
  assert.equal(calls.filter((c) => c === 'fill').length, 2, 'the surface and the grid: the smoke is not filled again');
});

test('the look: a preset and its overrides, kept within bounds; what is not a number keeps the preset\'s', () => {
  assert.deepEqual(resolveLook(undefined), resolveLook({ preset: 'panel' }));
  assert.deepEqual(resolveLook({ preset: 'no such preset' }), resolveLook({ preset: 'panel' }));
  const look = resolveLook({ preset: 'diffuser', size: 2, glow: -1, smoke: 0.5 });
  assert.deepEqual(look, { shape: 'square', size: 1, grid: '#000000', surface: '#2b2b28', glow: 0, smoke: 0.5 });
  assert.equal(resolveLook({ size: 0.1 }).size, 0.3);
  const typo = resolveLook({ preset: 'diffuser', size: 'big' as unknown as number, shape: 'hexagon' as 'round' });
  assert.equal(typo.size, 0.9, 'the preset\'s size');
  assert.equal(typo.shape, 'square');
  assert.equal(resolveLook({ shape: 'round' }).shape, 'round');
});
