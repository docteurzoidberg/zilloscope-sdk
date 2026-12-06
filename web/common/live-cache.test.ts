import assert from 'node:assert/strict';
import { test } from 'node:test';

import { LiveCache, liveFromText, liveToText } from './live-cache.js';
import { LiveType, VERSION } from './protocol.js';

/* A SNAPSHOT part: snapshot number, index, count, one byte of data; and a SENSED message */
const part = (number: number, index: number, count: number) =>
  Uint8Array.from([VERSION, LiveType.SNAPSHOT, 0, number, 0, index, count, 0xa0 + index]);
const values = (n: number) => Uint8Array.from([VERSION, LiveType.SENSED, 0, 1, n, 0, 0, 0, 0]);

test('a mirror arriving gets the last whole snapshot, then the values sent since', () => {
  const cache = new LiveCache();
  cache.add(values(1));
  assert.deepEqual(cache.messages(), [], 'values before any snapshot: nothing to follow from');
  cache.add(part(1, 0, 2));
  assert.deepEqual(cache.messages(), [], 'half a snapshot: nothing yet');
  cache.add(part(1, 1, 2));
  cache.add(values(2));
  cache.add(values(3));
  assert.deepEqual(cache.messages(), [part(1, 0, 2), part(1, 1, 2), values(2), values(3)]);
  cache.add(part(2, 0, 1));
  assert.deepEqual(cache.messages(), [part(2, 0, 1)], 'the next snapshot replaces it all');
});

test('a snapshot with a part missed is not kept; the one before stays', () => {
  const cache = new LiveCache();
  cache.add(part(1, 0, 1));
  cache.add(part(2, 0, 3));
  cache.add(part(2, 2, 3));
  cache.add(values(4));
  assert.deepEqual(cache.messages(), [part(1, 0, 1), values(4)]);
  cache.clear();
  assert.deepEqual(cache.messages(), []);
});

test('values kept after a snapshot are bounded', () => {
  const cache = new LiveCache();
  cache.add(part(1, 0, 1));
  for (let i = 0; i < 500; i++) cache.add(values(i % 256));
  assert.ok(cache.messages().length <= 121);
});

test('base64 in JSON and back', () => {
  const bytes = Uint8Array.from([0, 1, 2, 250, 255, 41]);
  assert.deepEqual(liveFromText(liveToText(bytes)), bytes);
});
