/* The mirror drawn on a canvas (mirror-view.ts), with a stand-in mirror and screen and a loop the test turns */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import type { Mirror } from './mirror';
import { MirrorView, type MirrorViewOptions } from './mirror-view';

function setup(options: MirrorViewOptions = {}) {
  const drawn: string[] = [];
  const mirror = { frameKnown: true, brightness: 200, step: 0, render() { return this.step ? Uint8Array.of(this.step) : null; } };
  const screen = { setBrightness: (v: number) => drawn.push(`brightness ${v}`), draw: (f: Uint8Array) => drawn.push(`frame ${f[0]}`) };
  let scheduled = 0;
  const frames = { request: () => ++scheduled, cancel: () => { scheduled = -1; } };
  const view = new MirrorView({} as HTMLCanvasElement, options, frames);
  view.show(mirror as unknown as Mirror, {}, screen);
  return { view, mirror, drawn, scheduled: () => scheduled };
}

test('each new step drawn at the device\'s brightness; nothing between steps', () => {
  const { view, mirror, drawn } = setup();
  view.frame();
  assert.deepEqual(drawn, [], 'no step rendered');
  mirror.step = 7;
  view.frame();
  assert.deepEqual(drawn, ['brightness 200', 'frame 7']);
});

test('what the mirror cannot know: drawn instead, or the screen held', () => {
  let other: Uint8Array | 'hold' | undefined = Uint8Array.of(42);
  const rendered: number[] = [];
  const { view, mirror, drawn } = setup({ override: () => other, rendered: (_, p) => rendered.push(p[0]), brightness: false });
  mirror.step = 1;
  view.frame();
  other = 'hold';
  mirror.step = 2;
  view.frame();
  other = undefined;
  mirror.step = 3;
  view.frame();
  assert.deepEqual(drawn, ['frame 42', 'frame 3'], 'no brightness asked: the frames as they are');
  assert.deepEqual(rendered, [1, 2, 3], 'each step rendered is told, whatever is drawn');
});

test('the frame known or not (the paint mode), told when it changes', () => {
  const told: boolean[] = [];
  const { view, mirror } = setup({ known: (k) => told.push(k) });
  view.frame();
  mirror.frameKnown = false;
  view.frame();
  view.frame();
  mirror.frameKnown = true;
  view.frame();
  assert.deepEqual(told, [false, true]);
});

test('the loop: started once, stopped', () => {
  const { view, scheduled } = setup();
  view.start();
  view.start();
  assert.equal(scheduled(), 1);
  view.stop();
  assert.equal(scheduled(), -1);
});
