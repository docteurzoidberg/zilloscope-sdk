/* The entities of ESPHome's web_server, as the ESPHome tab reads them */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { Entities, clock, device, colorQuery, commandUrl, detailUrl, duration, hexColor, signalBars } from './entities';

const SWITCH = { id: 'switch/PSU relay', domain: 'switch', name: 'PSU relay', icon: '', entity_category: 0, value: true, state: 'ON' };
const SIGNAL = { id: 'sensor/WiFi signal', domain: 'sensor', name: 'WiFi signal', icon: '', entity_category: 2, value: -62, state: '-62 dBm', uom: 'dBm' };

test('an entity comes with its first event, then its changes merge in', () => {
  const entities = new Entities();
  assert.equal(entities.state(SWITCH), 'changed');
  assert.equal(entities.state({ id: 'switch/PSU relay', value: false, state: 'OFF' }), 'changed');
  const relay = entities.byId.get('switch/PSU relay')!;
  assert.equal(relay.state, 'OFF');
  assert.equal(relay.domain, 'switch');
  assert.equal(relay.name, 'PSU relay');
});

test('a numeric value keeps a history', () => {
  const entities = new Entities();
  entities.state(SIGNAL);
  entities.state({ id: 'sensor/WiFi signal', value: -64, state: '-64 dBm' });
  assert.deepEqual(entities.byId.get('sensor/WiFi signal')!.history, [-62, -64]);
});

test('an entity whose first event was missed is asked for after a few events', () => {
  const entities = new Entities();
  const update = { id: 'sensor/Uptime', value: 12, state: '12 s' };
  assert.equal(entities.state(update), 'ignored');
  assert.equal(entities.state(update), 'ignored');
  assert.equal(entities.state(update), 'unknown');
  assert.equal(entities.state(update), 'ignored');
  assert.equal(detailUrl('sensor/Uptime'), '/sensor/Uptime?detail=all');
  assert.equal(detailUrl('sensor-wifi_signal'), '/sensor/wifi_signal?detail=all');
});

test('the groups: the categories, then the sorting groups of the YAML, by weight', () => {
  const entities = new Entities();
  entities.state(SWITCH);
  entities.state(SIGNAL);
  entities.state({ ...SWITCH, id: 'switch/Fan', name: 'Fan', sorting_group: 'Garage' });
  entities.sortingGroup({ name: 'Garage', sorting_weight: 5 });
  assert.deepEqual(entities.groups.map((g) => g.name), ['Controls', 'Garage', 'Configuration', 'Diagnostic']);
  assert.equal(entities.groupOf(entities.byId.get('switch/PSU relay')!), 'Controls');
  assert.equal(entities.groupOf(entities.byId.get('sensor/WiFi signal')!), 'Diagnostic');
  assert.equal(entities.groupOf(entities.byId.get('switch/Fan')!), 'Garage');
  assert.deepEqual(entities.sorted().map((e) => e.name), ['Fan', 'PSU relay', 'WiFi signal']);
});

test('a command goes to the entity by its name, or by its object id before ESPHome 2025.8', () => {
  assert.equal(commandUrl({ id: 'switch/PSU relay', domain: 'switch', name: 'PSU relay' }, 'turn_on'), '/switch/PSU%20relay/turn_on');
  assert.equal(commandUrl({ id: 'light/Matrix', domain: 'light', name: 'Matrix', device: 'Panel' }, 'toggle'), '/light/Panel/Matrix/toggle');
  assert.equal(commandUrl({ id: 'switch-psu_relay', domain: 'switch', name: 'PSU relay' }, 'turn_off'), '/switch/psu_relay/turn_off');
});

test('durations, the counter, the WiFi bars and colours', () => {
  assert.equal(duration(42), '42 s');
  assert.equal(duration(1443), '24 min');
  assert.equal(duration(3 * 3600 + 5 * 60), '3 h 05 min');
  assert.equal(duration(2 * 86400 + 3 * 3600), '2 d 03 h');
  assert.equal(clock(1443), '00:24:03');
  assert.equal(clock(86400 + 3661), '1 d 01:01:01');
  assert.deepEqual([-50, -62, -70, -80, -90].map(signalBars), [4, 3, 2, 1, 0]);
  assert.equal(hexColor({ r: 255, g: 8, b: 0 }), '#ff0800');
  assert.equal(colorQuery('#ff0800'), 'r=255&g=8&b=0');
});

test('a ping without the settings keeps those of the first one', () => {
  const first = device({ title: 'Zillominee', comment: '', ota: false, log: true, uptime: 10 });
  const next = device({ uptime: 20 }, first);
  assert.equal(next.title, 'Zillominee');
  assert.equal(next.uptime, 20);
});
