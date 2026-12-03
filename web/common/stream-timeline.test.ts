import assert from 'node:assert/strict';
import { test } from 'node:test';

import { StreamTimeline } from './stream-timeline.js';

/* A display state of version 2 at step `at`: the fields the timeline reads (state, mode, live) */
function state(at: number, mode: string, live = true, lifecycle = 'main'): string {
  return ['2', 'megazillo', '192', '64', 'abcd', String(at), lifecycle, '0', mode, 'none', '0', '-1', '0', '0', '255',
          '1', live ? '1' : '0', '1', '0', '60'].join(';');
}

test('a stream is live from the step it starts to the step it ends', () => {
  const t = new StreamTimeline();
  t.push(state(100, 'clock'));
  t.push(state(200, 'stream'));
  t.push(state(350, 'clock'));
  assert.equal(t.liveAt(150), false);
  assert.equal(t.liveAt(200), true);
  assert.equal(t.liveAt(349), true, 'the mirror still draws the stream after its end was published');
  assert.equal(t.liveAt(350), false);
  t.push(state(400, 'stream'));
  assert.equal(t.liveAt(399), false, 'between two streams: the mode');
  assert.equal(t.liveAt(420), true);
});

test('the stream mode without a source, or the device not in main, is not live', () => {
  const t = new StreamTimeline();
  t.push(state(10, 'stream', false));
  assert.equal(t.liveAt(20), false);
  t.push(state(30, 'stream', true, 'ota'));
  assert.equal(t.liveAt(40), false);
});

test('unknown before the first state, and across the wrap of the step counter', () => {
  const t = new StreamTimeline();
  assert.equal(t.liveAt(5), false);
  assert.equal(t.liveAt(-1), false, 'no step rendered yet');
  t.push(state(0xfffffff0, 'stream'));
  t.push(state(0x10, 'clock'));
  assert.equal(t.liveAt(0xfffffff8), true);
  assert.equal(t.liveAt(0x5), true);
  assert.equal(t.liveAt(0x10), false);
});

test('a state sent again with an older step restarts the timeline; clear forgets it', () => {
  const t = new StreamTimeline();
  t.push(state(500, 'stream'));
  t.push(state(300, 'clock'));
  assert.equal(t.liveAt(600), false);
  t.push(state(700, 'stream'));
  t.clear();
  assert.equal(t.liveAt(800), false);
  t.push('1;old;format');
  assert.equal(t.liveAt(800), false);
});
