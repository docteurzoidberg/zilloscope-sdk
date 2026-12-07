import assert from 'node:assert/strict';
import { test } from 'node:test';

import type { Info } from './channel';
import { pageTabs } from './tabs';

const info = (tabs?: Info['tabs']): Info =>
  ({ name: 't', protocol: 2, width: 35, height: 25, ws_port: 81, esphome_ui: false, features: ['home'],
     ...(tabs ? { tabs } : {}) });

test('the tabs the display lists, in its order, with their description', () => {
  const tabs = pageTabs(info([{ name: 'home', label: 'Home', description: 'the display' },
    { name: 'paint', label: 'Paint' }, { name: 'test', label: 'Test', description: 'a tab' }]));
  assert.deepEqual(tabs.map((t) => t.name), ['home', 'paint', 'test']);
  assert.deepEqual(tabs[2], { name: 'test', label: 'Test', description: 'a tab' });
  assert.equal(tabs[1].description, '');
});

test('a tab given twice, or malformed, left out', () => {
  const tabs = pageTabs(info([{ name: 'home', label: 'Home' }, { name: 'home', label: 'Other' },
    { name: '', label: 'X' }, { name: 'setup', label: '' }]));
  assert.deepEqual(tabs.map((t) => t.label), ['Home']);
});

test('no tab from a display that lists none (a firmware older than the page)', () => {
  assert.deepEqual(pageTabs(info()), []);
});
