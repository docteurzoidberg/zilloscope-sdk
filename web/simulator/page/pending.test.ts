/* The events of the device kept while the page loads a new mirror (pending.ts, WB2) */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { PendingEvents, type MirrorTarget } from './pending';

function target() {
  const calls: unknown[][] = [];
  const mirror: MirrorTarget = {
    input: (...a) => { calls.push(['input', ...a]); },
    lab: (...a) => { calls.push(['lab', ...a]); return true; },
    setClock: (...a) => { calls.push(['clock', ...a]); },
    setState: (...a) => { calls.push(['state', ...a]); },
    setText: (...a) => { calls.push(['text', ...a]); },
  };
  return { mirror, calls };
}

const DESCRIBED = { state: '2;p;35;25;f;10;main;10;clock;none;0;-1;0;0;255;1;1', text: '' };

test('nothing came: the description\'s state and text', () => {
  const pending = new PendingEvents();
  const { mirror, calls } = target();
  assert.equal(pending.applyTo(mirror, pending.begin(), DESCRIBED), true);
  assert.deepEqual(calls, [['state', DESCRIBED.state, '']]);
});

test('what came while it loaded is given after the description\'s values, the latest of each', () => {
  const pending = new PendingEvents();
  const generation = pending.begin();
  pending.input('meteo.temperature', '12');
  pending.input('meteo.temperature', '13');
  pending.lab({ kind: 'effect', name: 'lab', type: 'fire', params: {} });
  pending.setClock({ offset_ms: 1000, from_ms: 0, previous_ms: 0 });
  pending.display('2;p;35;25;f;99;main;99;meteo;none;0;-1;0;0;255;1;1', 1234);
  pending.notification('Porte\nouverte');
  const { mirror, calls } = target();
  assert.equal(pending.applyTo(mirror, generation, DESCRIBED), true);
  assert.deepEqual(calls, [
    ['input', 'meteo.temperature', '13'],
    ['lab', 'effect', 'lab', 'fire', {}],
    ['clock', { offset_ms: 1000, from_ms: 0, previous_ms: 0 }],
    ['state', '2;p;35;25;f;99;main;99;meteo;none;0;-1;0;0;255;1;1', 'Porte\nouverte', 1234],
  ]);
});

test('a load overtaken by a newer description gives nothing; a new description forgets what came before', () => {
  const pending = new PendingEvents();
  const first = pending.begin();
  pending.notification('old');
  const second = pending.begin();
  const { mirror, calls } = target();
  assert.equal(pending.isCurrent(first), false);
  assert.equal(pending.applyTo(mirror, first, DESCRIBED), false);
  assert.deepEqual(calls, []);
  assert.equal(pending.applyTo(mirror, second, DESCRIBED), true);
  assert.deepEqual(calls, [['state', DESCRIBED.state, '']]);
});
