/* What the card reads from Home Assistant (entities.ts) */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { currentEntity, notificationEntity, offlineSince, readHeader, resolveEntity, slug, writeHeader, type Hass } from './entities';

function hass(entities: [string, string][], devices: [string, string][], states: string[] = entities.map(([e]) => e)): Hass {
  return {
    states: Object.fromEntries(states.map((id) => [id, { state: 'x', attributes: {} }])),
    services: {},
    devices: Object.fromEntries(devices.map(([id, name]) => [id, { id, name }])),
    entities: Object.fromEntries(entities.map(([entity_id, device_id]) => [entity_id, { entity_id, device_id }])),
    callService: async () => undefined,
  };
}

test('slug: as Home Assistant names entities', () => {
  assert.equal(slug('Salle à manger — Zillominee'), 'salle_a_manger_zillominee');
});

test('the device: by id, by name, the one with a display_state sensor among the same names', () => {
  const h = hass([['media_player.zillominee', 'player'], ['sensor.zillominee_display_state', 'display']],
                 [['player', 'Zillominee'], ['display', 'Zillominee']]);
  assert.equal(resolveEntity({ device: 'Zillominee' }, h), 'sensor.zillominee_display_state');
  assert.equal(resolveEntity({ device: 'zillominee' }, h), 'sensor.zillominee_display_state', 'by its slug');
  assert.equal(resolveEntity({ device: 'display' }, h), 'sensor.zillominee_display_state', 'by its id');
  assert.equal(resolveEntity({ device: 'player' }, h), undefined, 'a device without the sensor');
  assert.equal(resolveEntity({ entity: 'sensor.other_display_state' }, h), 'sensor.other_display_state');
});

test('the sensor found again when it is gone (the device added again: …_2)', () => {
  const before = hass([['sensor.zillominee_display_state', 'd1']], [['d1', 'Zillominee']]);
  assert.equal(currentEntity({ device: 'Zillominee' }, before, undefined), 'sensor.zillominee_display_state');
  const after = hass([['sensor.zillominee_display_state_2', 'd2']], [['d2', 'Zillominee']]);
  assert.equal(currentEntity({ device: 'Zillominee' }, after, 'sensor.zillominee_display_state'),
               'sensor.zillominee_display_state_2');
  assert.equal(notificationEntity({}, 'sensor.zillominee_display_state_2'), 'sensor.zillominee_display_notification_2');
  assert.equal(notificationEntity({}, 'sensor.zillominee_display_state'), 'sensor.zillominee_display_notification');
  const gone = hass([], []);
  assert.equal(currentEntity({ device: 'Zillominee' }, gone, 'sensor.zillominee_display_state'),
               'sensor.zillominee_display_state', 'nothing else: the one known, shown not found');
});

test('offline since: the time today, the date before', () => {
  const now = new Date(2026, 11, 2, 18, 0);
  assert.equal(offlineSince({ state: 'unavailable', attributes: {}, last_changed: new Date(2026, 11, 2, 9, 5).toISOString() }, now),
               'SINCE 09:05');
  assert.equal(offlineSince({ state: 'unavailable', attributes: {}, last_changed: new Date(2026, 10, 30, 23, 59).toISOString() }, now),
               'SINCE 30 NOV 23:59');
  assert.equal(offlineSince({ state: 'unavailable', attributes: {}, last_changed: 'never' }, now), '');
  assert.equal(offlineSince(undefined, now), '');
});

test('offline since: in the device\'s time zone, whatever the browser\'s', () => {
  const now = new Date(Date.UTC(2026, 11, 2, 18, 0));
  const gone = { state: 'unavailable', attributes: {}, last_changed: '2026-12-02T08:05:00Z' };
  assert.equal(offlineSince(gone, now, 60), 'SINCE 09:05', 'Paris in winter');
  assert.equal(offlineSince(gone, now, -600), 'SINCE 1 DEC 22:05', 'Hawaii: the day before there');
});

test('the header kept in the browser: what is unreadable is ignored, a refusal does not throw', () => {
  const items = new Map<string, string>();
  const storage = { getItem: (k: string) => items.get(k) ?? null, setItem: (k: string, v: string) => void items.set(k, v) };
  const header = { project: 'zillominee', width: 35, height: 25, fingerprint: 'abc' };
  writeHeader('sensor.a', header, storage);
  assert.deepEqual(readHeader('sensor.a', storage), header);
  items.set('zilloscope-card:sensor.a', '{not json');
  assert.equal(readHeader('sensor.a', storage), undefined);
  items.set('zilloscope-card:sensor.a', '{"project":"zillominee","width":"35"}');
  assert.equal(readHeader('sensor.a', storage), undefined, 'a header of another shape');
  const refusing = { getItem: () => { throw new Error('denied'); }, setItem: () => { throw new Error('quota'); } };
  assert.equal(readHeader('sensor.a', refusing), undefined);
  assert.doesNotThrow(() => writeHeader('sensor.a', header, refusing));
  assert.equal(readHeader('sensor.a', undefined), undefined, 'no storage at all');
});
