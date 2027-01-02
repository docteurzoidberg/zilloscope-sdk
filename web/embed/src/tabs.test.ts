import assert from 'node:assert/strict';
import { test } from 'node:test';

import type { Info } from './channel';
import { pageTabs, storageVolumes } from './tabs';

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

test('a tab that goes with a volume, there only while the volume is', () => {
  const card = info([{ name: 'home', label: 'Home' }, { name: 'files', label: 'Files', volume: 'sd' }]);
  const names = (volumes?: string[]) => pageTabs(card, volumes).map((t) => t.name);
  assert.deepEqual(names(), ['home']);
  assert.deepEqual(names(['flash']), ['home']);
  const items = new TextEncoder().encode('{"images":[],"used":0,"total":9,"volumes":[{"name":"flash"},{"name":"sd"}]}');
  assert.deepEqual(names(storageVolumes(items)), ['home', 'files']);
  assert.deepEqual(storageVolumes(new TextEncoder().encode('{"images":[]}')), []);
});

test('a tab whose view is a module of its component', () => {
  const [tab] = pageTabs(info([{ name: 'own', label: 'Own', view: 'zs-own' }]));
  assert.equal(tab.view, 'zs-own');
});

test('a tab given twice, or malformed, left out', () => {
  const tabs = pageTabs(info([{ name: 'home', label: 'Home' }, { name: 'home', label: 'Other' },
    { name: '', label: 'X' }, { name: 'setup', label: '' }]));
  assert.deepEqual(tabs.map((t) => t.label), ['Home']);
});

test('no tab from a display that lists none (a firmware older than the page)', () => {
  assert.deepEqual(pageTabs(info()), []);
});
