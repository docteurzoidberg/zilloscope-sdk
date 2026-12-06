/* The card's link to a simulator's page (simulator-link.ts), against a fake WebSocket */
import assert from 'node:assert/strict';
import { beforeEach, mock, test } from 'node:test';

import { NO_CLOCK_SHIFT, type LabDefinition } from '../simulator/shared/messages';
import { FakeSocket } from './fake-socket';
import { SimulatorLink } from './simulator-link';

beforeEach(() => {
  FakeSocket.install();
  mock.timers.reset();
  mock.timers.enable({ apis: ['setTimeout'] });
});

function link(option: string | string[]) {
  const seen: string[] = [];
  const frames: Uint8Array[] = [];
  const live: Uint8Array[] = [];
  const simulator = new SimulatorLink(option, {
    described: (base, project) => seen.push(`described ${base} ${project}`),
    defined: (d) => seen.push(`defined ${d.name}`),
    clock: () => seen.push('clock'),
    frame: (f) => frames.push(f),
    live: (m) => live.push(m),
  });
  return { simulator, seen, frames, live };
}

const definition = (name: string): LabDefinition => ({ kind: 'effect', name, type: 'fire', params: {} });

test('several addresses: the first to open is kept, the others closed', () => {
  const { simulator, seen } = link(['http://192.0.2.21:8771/', 'http://localhost:8771']);
  simulator.open();
  const [lan, local] = FakeSocket.all;
  assert.equal(lan.url, 'ws://192.0.2.21:8771/ws');
  local.open();
  assert.equal(lan.closed, true);
  local.receive(JSON.stringify({ t: 'describe', description: { project: 'zillominee' }, lab: [definition('a')] }));
  assert.deepEqual(seen, ['described http://localhost:8771 zillominee']);
  assert.deepEqual(simulator.lab.map((d) => d.name), ['a']);
  assert.deepEqual(simulator.clock, NO_CLOCK_SHIFT, 'a simulator older than the clock shift sends none');
  local.receive(JSON.stringify({ t: 'lab', definition: definition('a') }));
  local.receive(JSON.stringify({ t: 'lab', definition: definition('b') }));
  assert.deepEqual(simulator.lab.map((d) => d.name), ['a', 'b'], 'a definition again replaces the one of its name');
  lan.open();
  assert.equal(lan.closed, true, 'one that opens late is closed');
});

test('all refused: tried again; closed: no more tries, a late answer ignored', () => {
  const { simulator, seen } = link(['http://a:1', 'http://b:2']);
  simulator.open();
  FakeSocket.all[0].fail();
  mock.timers.tick(3000);
  assert.equal(FakeSocket.all.length, 2, 'one still trying');
  FakeSocket.all[1].fail();
  mock.timers.tick(3000);
  assert.equal(FakeSocket.all.length, 4, 'both failed: a new round');
  simulator.close();
  assert.ok(FakeSocket.all.slice(2).every((s) => s.closed));
  FakeSocket.all[2].open();
  assert.deepEqual(seen, []);
  mock.timers.tick(10_000);
  assert.equal(FakeSocket.all.length, 4);
});

test('frames and messages that are not the simulator\'s', () => {
  const { simulator, frames, seen, live } = link('http://a:1');
  simulator.open();
  const socket = FakeSocket.all[0];
  socket.open();
  socket.receive(new Uint8Array([1, 2, 3]));
  assert.deepEqual([...frames[0]], [1, 2, 3]);
  socket.receive('{not json');
  socket.receive(JSON.stringify({ t: 'clock', clock: NO_CLOCK_SHIFT }));
  assert.deepEqual(seen, ['clock']);
  socket.receive(JSON.stringify({ t: 'live', data: 'AiogBA==' }));
  assert.deepEqual([...live[0]], [2, 42, 32, 4], 'a live feature\'s message, from base64');
  simulator.send({ t: 'restart' } as never);
  assert.equal(socket.sent.length, 1);
  socket.drop();
  mock.timers.tick(3000);
  assert.equal(FakeSocket.all.length, 2, 'closed by the simulator: tried again');
});
