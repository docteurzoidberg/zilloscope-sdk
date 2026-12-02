/* The home feature's CALL payload, as home_feature.cpp reads it */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { encodeCall } from './client';

test('a service without arguments', () => {
  assert.deepEqual([...encodeCall('mode_next')], [9, ...Buffer.from('mode_next'), 0]);
});

test('a service with arguments: names on a byte, values on two', () => {
  assert.deepEqual([...encodeCall('notify', { type: 1, content: 'Été' })], [
    6, ...Buffer.from('notify'), 2,
    4, ...Buffer.from('type'), 1, 0, ...Buffer.from('1'),
    7, ...Buffer.from('content'), 5, 0, ...Buffer.from('Été'),
  ]);
});
