/* The setup feature's payloads, as setup_feature.cpp reads and writes them */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { calibrationLine, encodeCommand, encodeText, parseProcedure, parseSetupState } from './client';

test('BEGIN and RESET: the extension on a byte', () => {
  assert.deepEqual([...encodeText('test')], [4, ...Buffer.from('test')]);
});

test('COMMAND: the key on a byte, the value on two', () => {
  assert.deepEqual([...encodeCommand('offset', 'Été')], [6, ...Buffer.from('offset'), 5, 0, ...Buffer.from('Été')]);
});

test('a procedure: read, or refused when a field is of another kind', () => {
  const ok = { extension: 'x', title: 'X', version: 1, results: ['a'], steps: [{ instruction: 'GO',
    values: [{ key: 'v', label: 'V', unit: '' }], controls: [{ kind: 'slider', key: 's', label: 'S', min: 0, max: 1, step: 0.1 },
      { kind: 'button', key: 'b', label: 'B' }] }] };
  assert.deepEqual(parseProcedure(JSON.stringify(ok)), ok);
  assert.equal(parseProcedure(JSON.stringify({ ...ok, steps: [] })), undefined, 'no step');
  assert.equal(parseProcedure(JSON.stringify({ ...ok, steps: [{ ...ok.steps[0], controls: [{ kind: 'dial', key: 'd',
    label: 'D' }] }] })), undefined, 'an unknown control');
  assert.equal(parseProcedure('not json'), undefined);
});

test('a state: read, or refused', () => {
  const ok = { extension: '', step: 0, ready: false, live: {}, states: { x: 'not set' }, defaults: { x: {} } };
  assert.deepEqual(parseSetupState(JSON.stringify(ok)), ok);
  assert.equal(parseSetupState(JSON.stringify({ ...ok, live: { a: 1 } })), undefined, 'a live value not a text');
});

test('the calibration line to copy into the hardware YAML', () => {
  assert.equal(calibrationLine({}), '');
  assert.equal(calibrationLine({ offset: '7', axis: 'x', gain: '-0.25', on: 'true' }),
               'calibration: { offset: 7, axis: "x", gain: -0.25, on: true }');
});
