/* Which pages may open the simulator's WebSocket, and which files its Vite servers refuse */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { DENIED_FILES, originCheck } from './access';

test('a tool, the own page and the listed origins are let in; other sites are not', () => {
  const allowed = originCheck(['http://homeassistant.local:8123', '', 'not an origin', 'https://ha.example.org/']);
  assert.ok(allowed(undefined, 'localhost:8771'), 'no Origin: a tool');
  assert.ok(allowed('http://localhost:8771', 'localhost:8771'));
  assert.ok(allowed('http://192.0.2.21:8771', '192.0.2.21:8771'));
  assert.ok(allowed('http://[::1]:8771', '[::1]:8771'));
  assert.ok(allowed('http://pc.local:8771', 'pc.local:8771'));
  assert.ok(allowed('http://homeassistant.local:8123', '192.0.2.21:8771'), "Home Assistant's card");
  assert.ok(allowed('https://ha.example.org', '192.0.2.21:8771'));
  assert.ok(!allowed('https://evil.example', 'localhost:8771'), 'another site');
  assert.ok(!allowed('http://localhost:5173', 'localhost:8771'), 'another port of the PC');
  assert.ok(!allowed('http://evil.example:8771', 'evil.example:8771'), 'a DNS rebinding');
  assert.ok(!allowed('null', 'localhost:8771'), 'a sandboxed page');
});

test('the simulators’ state and local notes are never served', () => {
  for (const pattern of ['**/.state/**', '*.local.md', '.env', '**/.git/**']) assert.ok(DENIED_FILES.includes(pattern));
});
