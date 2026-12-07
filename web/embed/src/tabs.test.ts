import assert from 'node:assert/strict';
import { test } from 'node:test';

import type { Info } from './channel';
import { pageTabs } from './tabs';

const FEATURES = [{ name: 'home', label: 'Home' }, { name: 'paint', label: 'Paint' }];
const info = (features: string[], tabs?: Info['tabs']): Info =>
  ({ name: 't', protocol: 2, width: 35, height: 25, ws_port: 81, esphome_ui: false, features, ...(tabs ? { tabs } : {}) });

test('the features the display has, in the page\'s order, without any extension tab', () => {
  assert.deepEqual(pageTabs(info(['paint', 'home']), FEATURES).map((t) => t.name), ['home', 'paint']);
  assert.deepEqual(pageTabs(info(['home']), FEATURES).map((t) => [t.name, t.extension]), [['home', false]]);
});

test('the extensions\' tabs after the features, with their description', () => {
  const tabs = pageTabs(info(['home'], [{ name: 'test', label: 'Test', description: 'a tab' }]), FEATURES);
  assert.deepEqual(tabs[1], { name: 'test', label: 'Test', description: 'a tab', extension: true });
});

test('a tab named as a feature, or malformed, left out', () => {
  const tabs = pageTabs(info(['home'], [{ name: 'home', label: 'Other' }, { name: '', label: 'X' },
    { name: 'setup', label: '' }]), FEATURES);
  assert.deepEqual(tabs.map((t) => t.label), ['Home']);
});

test('the Setup tab only when the display has the setup feature (a compiled extension with a setup assistant)', () => {
  const features = [...FEATURES, { name: 'setup', label: 'Setup' }];
  assert.deepEqual(pageTabs(info(['home', 'paint', 'setup']), features).map((t) => t.name), ['home', 'paint', 'setup']);
  assert.deepEqual(pageTabs(info(['home']), features).map((t) => t.name), ['home'], 'a display without one');
});
