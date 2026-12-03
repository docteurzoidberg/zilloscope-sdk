/* INFO and STATE of the home feature, read through guards (client.ts): what this page cannot read is left out */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { parseInfo, parseState } from './client';

const INFO = { project: 'zillominee', modes: [{ name: 'clock', type: 'clock' }], effects: ['fire'],
               notification_types: [{ name: 'info', value: 0 }], mirror: true };
const STATE = { display: '2;zillominee;35;25;abc123;0;main;0;clock;none;0;-1;0;0;255;1;1', text: '', on: true, brightness: 80, mode: 'clock', effect: 'none',
                inputs: { weather: 'sunny' } };

test('INFO: read, or left out when a field is missing or of another type', () => {
  assert.deepEqual(parseInfo(JSON.stringify(INFO)), INFO);
  assert.equal(parseInfo('{not json'), undefined);
  assert.equal(parseInfo(JSON.stringify({ ...INFO, effects: 'fire' })), undefined);
  assert.equal(parseInfo(JSON.stringify({ ...INFO, modes: [{ name: 3 }] })), undefined);
  assert.equal(parseInfo(JSON.stringify({ ...INFO, notification_types: [{ name: 'info' }] })), undefined);
  assert.equal(parseInfo('[]'), undefined);
});

test('STATE: read, or left out', () => {
  assert.deepEqual(parseState(JSON.stringify(STATE)), STATE);
  assert.equal(parseState(JSON.stringify({ ...STATE, brightness: '80' })), undefined);
  assert.equal(parseState(JSON.stringify({ ...STATE, inputs: { weather: 1 } })), undefined);
  assert.equal(parseState(JSON.stringify({ ...STATE, on: undefined })), undefined);
  assert.equal(parseState('null'), undefined);
});
