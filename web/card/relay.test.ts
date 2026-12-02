/* The card's link to the relay (relay.ts), against a fake WebSocket */
import assert from 'node:assert/strict';
import { beforeEach, mock, test } from 'node:test';

import { FakeSocket } from './fake-socket';
import { RelayLink, relayMismatch } from './relay';

const URL = 'ws://relay:8771/ws/zillominee';
const SIZE = 35 * 25 * 3;

beforeEach(() => {
  FakeSocket.install();
  mock.timers.reset();
  mock.timers.enable({ apis: ['setTimeout'] });
});

function link(size: number | undefined = SIZE) {
  let changes = 0;
  const relay = new RelayLink(URL, { changed: () => changes++, size: () => size });
  relay.open();
  return { relay, socket: FakeSocket.all.at(-1)!, changes: () => changes };
}

test('the hello and the stream frames', () => {
  const { relay, socket, changes } = link();
  socket.open();
  socket.receive(JSON.stringify({ t: 'relay', name: 'Zillominee', width: 35, height: 25, active: false }));
  assert.deepEqual(relay.hello, { name: 'Zillominee', width: 35, height: 25 });
  assert.equal(relay.stream.active, false);
  assert.ok(changes() >= 2);
  socket.receive(new Uint8Array(SIZE).fill(7));
  assert.equal(relay.stream.active, true, 'a frame: a stream is shown');
  assert.equal(relay.stream.take()?.[0], 7);
  assert.equal(relay.stream.take(), undefined, 'drawn once');
  socket.receive(new Uint8Array(SIZE + 3));
  assert.equal(relay.stream.take(), undefined, 'another display\'s size: not drawn');
  socket.receive('not json');
  socket.receive(JSON.stringify({ t: 'relay', width: 'x' }));
  assert.equal(relay.hello?.width, undefined, 'a field of another type is not taken');
});

test('watching the paint mode: said once, the drawing kept apart from the stream', () => {
  const { relay, socket } = link();
  relay.watch(true);
  assert.deepEqual(socket.sent, [], 'not before the connection');
  socket.open();
  assert.deepEqual(socket.sent.map((m) => JSON.parse(m)), [{ t: 'watch', paint: true }], 'said at the connection');
  relay.watch(true);
  assert.equal(socket.sent.length, 1, 'once');
  socket.receive(JSON.stringify({ t: 'paint', live: true }));
  socket.receive(new Uint8Array(SIZE).fill(9));
  assert.equal(relay.paintFrame?.[0], 9);
  assert.equal(relay.paintNew, true);
  assert.equal(relay.stream.take(), undefined, 'not a stream frame');
  relay.watch(false);
  assert.deepEqual(JSON.parse(socket.sent.at(-1)!), { t: 'watch', paint: false });
  assert.equal(relay.paintLive, false);
  assert.equal(relay.paintFrame, undefined);
});

test('refused twice: said, tried again all the same; close() stops for good', () => {
  const { relay, socket } = link();
  socket.drop();
  assert.equal(relay.refused, '');
  mock.timers.tick(3000);
  assert.equal(FakeSocket.all.length, 2, 'tried again after 3 s');
  FakeSocket.all[1].drop();
  assert.match(relay.refused, /does not answer/);
  mock.timers.tick(3000);
  FakeSocket.all[2].open();
  assert.equal(relay.refused, '', 'open again: the message goes');
  relay.close();
  assert.equal(FakeSocket.all[2].closed, true);
  FakeSocket.all[2].drop();
  mock.timers.tick(10_000);
  assert.equal(FakeSocket.all.length, 3, 'no retry after close()');
});

test('the relay\'s display must be the card\'s', () => {
  assert.equal(relayMismatch(URL, { width: 35, height: 25 }, 35, 25), '');
  assert.equal(relayMismatch(URL, undefined, 35, 25), '');
  assert.match(relayMismatch(URL, { name: 'Megazillo', width: 192, height: 64 }, 35, 25),
               /serves a display of 192 × 64 \(Megazillo\), not this 35 × 25 one/);
});
