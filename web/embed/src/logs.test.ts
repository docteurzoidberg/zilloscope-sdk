/* The display's log lines as ESPHome's web_server sends them */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { parseLog } from './logs';

test('a log event gives its level, tag and text', () => {
  assert.deepEqual(parseLog('\x1b[0;32m[I][app:029]: Running through setup()\x1b[0m'),
    { level: 'i', tag: 'app:029', text: 'Running through setup()' });
  assert.deepEqual(parseLog('\x1b[1;31m[E][wifi:123]: Connection lost\x1b[0m'),
    { level: 'e', tag: 'wifi:123', text: 'Connection lost' });
});

test('the task a line comes from goes with its tag', () => {
  assert.deepEqual(parseLog('\x1b[0;33m[W][web_server_idf:206]\x1b[1;31m[httpd]\x1b[0;33m: Content length is required\x1b[0m'),
    { level: 'w', tag: 'web_server_idf:206 [httpd]', text: 'Content length is required' });
});

test('a message of several lines keeps them', () => {
  const line = parseLog('\x1b[0;35m[C][zilloscope:042]: Zilloscope:\n  Size: 35 x 25\n  Modes: 5\x1b[0m');
  assert.equal(line?.level, 'c');
  assert.equal(line?.text, 'Zilloscope:\n  Size: 35 x 25\n  Modes: 5');
});

test('what is not a log line is left out', () => {
  assert.equal(parseLog(''), null);
  assert.equal(parseLog('hello'), null);
});
