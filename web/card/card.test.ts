/* The card element in a page (happy-dom): its configuration given twice, its place on the page, Home Assistant's
   updates, a module that does not load. The links it holds are tested on their own (relay.test.ts,
   simulator-link.test.ts); here, that the card opens and closes them when it should. */
import assert from 'node:assert/strict';
import { before, beforeEach, test } from 'node:test';

import { Window } from 'happy-dom';

import { FakeSocket } from './fake-socket';
import type { Hass } from './entities';

const window = new Window({ url: 'http://homeassistant.local:8123/' });
const frames: number[] = [];
before(async () => {
  for (const key of ['window', 'document', 'HTMLElement', 'customElements', 'IntersectionObserver', 'localStorage',
                     'HTMLCanvasElement', 'Node'] as const) {
    Object.defineProperty(globalThis, key, { value: key === 'window' ? window : window[key], configurable: true });
  }
  let next = 0;
  Object.assign(globalThis, {
    requestAnimationFrame: () => { frames.push(++next); return next; },
    cancelAnimationFrame: (id: number) => { frames.splice(frames.indexOf(id), 1); },
  });
  await import('./zilloscope-card');
});

beforeEach(() => {
  FakeSocket.install();
  frames.length = 0;
  window.document.body.replaceChildren();
  window.localStorage.clear();
});

type Card = HTMLElement & { setConfig(config: object): void; hass: Hass };

const STATE = '2;zillominee;35;25;abc123;0;main;0;clock;;0;0;0;0;255;1;1';

function hass(states: Record<string, string>): Hass {
  return {
    states: Object.fromEntries(Object.entries(states).map(([id, state]) => [id, { state, attributes: {} }])),
    services: {},
    devices: { d1: { id: 'd1', name: 'Zillominee' } },
    entities: { 'sensor.zillominee_display_state': { entity_id: 'sensor.zillominee_display_state', device_id: 'd1' } },
    callService: async () => undefined,
  };
}

function card(config: object): Card {
  const element = window.document.createElement('zilloscope-card') as unknown as Card;
  element.setConfig(config);
  window.document.body.append(element as never);
  return element;
}

const message = (c: Card) => (c.shadowRoot!.querySelector('.message') as HTMLElement);

test('configured again: the links of the first configuration closed, the new ones opened', () => {
  const c = card({ device: 'Zillominee', relay: 'ws://a:8771/ws/x', simulator: 'http://pc:8771' });
  const [relayA, sim] = [FakeSocket.to('ws://a:8771/ws/x')[0], FakeSocket.to('ws://pc:8771/ws')[0]];
  assert.ok(relayA && sim, 'both opened once on the page');
  c.setConfig({ device: 'Zillominee', relay: 'ws://b:8771/ws/x' });
  assert.equal(relayA.closed, true);
  assert.equal(sim.closed, true, 'no simulator any more');
  assert.equal(FakeSocket.to('ws://b:8771/ws/x').length, 1);
  relayA.drop();
  assert.equal(FakeSocket.to('ws://a:8771/ws/x').length, 1, 'the old relay is not tried again');
});

test('taken off the page: links closed, the frame loop stopped; put back: open again', () => {
  const c = card({ device: 'Zillominee', relay: 'ws://a:8771/ws/x', simulator: 'http://pc:8771' });
  assert.equal(frames.length, 1, 'one frame loop');
  c.remove();
  assert.ok(FakeSocket.all.every((s) => s.closed));
  assert.equal(frames.length, 0);
  window.document.body.append(c as never);
  assert.equal(FakeSocket.all.filter((s) => !s.closed).length, 2);
  assert.equal(frames.length, 1);
});

test('not configured on the page yet: nothing opened before it is put there', () => {
  const element = window.document.createElement('zilloscope-card') as unknown as Card;
  element.setConfig({ device: 'Zillominee', relay: 'ws://a:8771/ws/x' });
  assert.equal(FakeSocket.all.length, 0);
});

test('the messages of what is missing, and a stored header that is unreadable', async () => {
  const c = card({ device: 'Nowhere' });
  c.hass = hass({});
  assert.match(message(c).textContent!, /Nowhere: no such device/);
  window.localStorage.setItem('zilloscope-card:sensor.zillominee_display_state', '{broken');
  const d = card({ device: 'Zillominee' });
  assert.doesNotThrow(() => { d.hass = hass({ 'sensor.zillominee_display_state': 'unavailable' }); });
  assert.match(message(d).textContent!, /waiting for the device's display state/);
  d.hass = hass({ 'sensor.zillominee_display_state': STATE });
  assert.equal(window.localStorage.getItem('zilloscope-card:sensor.zillominee_display_state'),
               JSON.stringify({ project: 'zillominee', width: 35, height: 25, fingerprint: 'abc123' }), 'kept for the next time');
});

test('a module that does not load: said, with a retry button', async () => {
  const c = card({ device: 'Zillominee', module_url: '/nowhere/{project}.js' });
  c.hass = hass({ 'sensor.zillominee_display_state': STATE });
  for (let i = 0; i < 50 && message(c).hidden; i++) await new Promise((r) => setTimeout(r, 10));
  assert.match(message(c).textContent!, /zillominee: mirror module not loaded \(\/nowhere\/zillominee\.js\?v=abc123&abi=\d+\)/);
  assert.match(message(c).textContent!, /tried again in 30 s/);
  assert.ok(message(c).querySelector('button'), 'retry');
});
