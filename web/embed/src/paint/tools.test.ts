/* The paint tab's tools and the settings the browser keeps (tools.ts) */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { MAX_SIZE, TOOLS, keptSettings, tool, type ToolId } from './tools';

test('a tool unknown (kept by another version): the first one, not a page that fails', () => {
  assert.equal(tool('line').id, 'line');
  assert.equal(tool('spray' as ToolId), TOOLS[0]);
});

test('the settings kept: only the known ones, valid', () => {
  assert.deepEqual(keptSettings({ tool: 'rect', size: 3, filled: true, primary: 'ff0000', secondary: '00FF00', grid: false }),
                   { tool: 'rect', size: 3, filled: true, primary: 'ff0000', secondary: '00FF00', grid: false });
  assert.deepEqual(keptSettings({ tool: 'spray', size: MAX_SIZE + 1, filled: 'yes', primary: 'red', channel: {}, session: 1 }), {},
                   'nothing unknown nor invalid, and no other key of the element');
  assert.deepEqual(keptSettings(null), {});
  assert.deepEqual(keptSettings('text'), {});
});
