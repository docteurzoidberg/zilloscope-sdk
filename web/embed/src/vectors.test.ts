/* The page's side of the web channel's shared messages, tests/web-channel/vectors.txt: the ones it writes are those
   bytes (HELLO_REQUEST, PING, CANVAS_REQUEST, CALL, SAVE), the ones it reads give what they say (HELLO, PONG, ERROR,
   CANVAS, the fallback's framing). The display's and the relay's tests read the same file. */
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

import { HomeType, PaintType, StorageType } from '../../common/protocol';
import { Channel, ErrorCode, HEADER, Type, VERSION, frame, helloFeatures, unframe, type ChannelHost } from './channel';
import { encodeCall } from './home/client';
import { PaintSession } from './paint/session';
import { encodeSave } from './paint/stores';

const VECTORS = new Map<string, Uint8Array>();
for (const line of readFileSync(new URL('../../../tests/web-channel/vectors.txt', import.meta.url), 'utf8').split('\n')) {
  if (!line.trim() || line.startsWith('#')) continue;
  const [name, ...hex] = line.trim().split(/\s+/);
  VECTORS.set(name, Uint8Array.from(hex.join('').match(/../g) ?? [], (byte) => parseInt(byte, 16)));
}
const vector = (name: string): Uint8Array => {
  const bytes = VECTORS.get(name);
  assert.ok(bytes, `no ${name} in tests/web-channel/vectors.txt`);
  return bytes;
};
const payload = (name: string) => vector(name).subarray(HEADER);

test('what the page writes: the shared bytes', () => {
  assert.deepEqual(frame(Type.HELLO_REQUEST, new Uint8Array()), vector('hello_request'));
  assert.deepEqual(frame(Type.PING, Uint8Array.of(1, 2, 3, 4)), vector('ping'));
  assert.deepEqual(frame(PaintType.CANVAS_REQUEST, new Uint8Array(), 7), vector('canvas_request'));
  assert.deepEqual(frame(HomeType.CALL, encodeCall('notify', { type: 1, content: 'Hello' }), 5), vector('call_notify'));
  assert.deepEqual(frame(StorageType.SAVE, encodeSave(300, 'left'), 9), vector('save'));
});

/* A channel that reads what it is given, as from the display */
function channel(): { channel: Channel; dispatch: (message: Uint8Array) => void } {
  const host: ChannelHost = { socket: () => { throw new Error('no socket'); }, fetch: () => new Promise(() => {}), now: () => 0 };
  const c = new Channel({ name: 't', protocol: VERSION, width: 35, height: 25, ws_port: 81, esphome_ui: false, features: [] },
                        host);
  return { channel: c, dispatch: (message) => (c as unknown as { dispatch(m: Uint8Array): void }).dispatch(message) };
}

test('what the page reads: HELLO, ERROR, the fallback framing', () => {
  assert.deepEqual(helloFeatures(payload('hello')), [{ name: 'home', first: 24, last: 29 }, { name: 'paint', first: 16, last: 20 }]);
  const { channel: c, dispatch } = channel();
  dispatch(vector('hello'));
  assert.equal(c.problem, null, 'the display of the vectors: the page\'s size, the page\'s ranges');
  const errors: number[][] = [];
  c.onError((code, type, request) => errors.push([code, type, request]));
  dispatch(vector('error_version'));
  assert.deepEqual(errors, [[ErrorCode.VERSION, Type.PING, 0]]);
  assert.deepEqual(unframe(vector('http_pong_hello')), [vector('pong'), vector('hello')]);
  assert.equal(new DataView(payload('pong').buffer, payload('pong').byteOffset).getUint32(0, true), 0x04030201,
               'PONG gives the token back');
});

test('what the page reads: CANVAS', () => {
  const session = new PaintSession(2, 1, { send: () => true }, () => 0);
  session.canvas.data.fill(255);
  session.receive(PaintType.CANVAS, payload('canvas'));
  assert.deepEqual([...session.canvas.data], [0, 0, 0, 0, 0, 0], 'the 2 x 1 drawing, black');
});
