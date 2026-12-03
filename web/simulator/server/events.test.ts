/* What the simulated device publishes, as the server reads it (events.ts; sim.cpp, event_value) */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { parseEvents } from './events';

test('a value with line breaks and backslashes arrives whole', () => {
  // As sim.cpp writes them: a notification of two lines, an input with a backslash, a value with an equals sign
  const text = 'notification=Porte\\nouverte\ninput.meteo.condition=a\\\\b\\r\ndisplay=2;p=x\n';
  assert.deepEqual(parseEvents(text), [
    ['notification', 'Porte\nouverte'],
    ['input.meteo.condition', 'a\\b\r'],
    ['display', '2;p=x'],
  ]);
  assert.deepEqual(parseEvents(''), []);
});
