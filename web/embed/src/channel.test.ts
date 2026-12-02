/* The channel's states with a display that goes away and comes back, played on a clock of the test: a fake
   WebSocket and a fake fetch, mocked timers */
import assert from 'node:assert/strict';
import { mock, test } from 'node:test';

import { Channel, POST_TIMEOUT_MS, SILENCE_MS, Type, VERSION, type ChannelHost, type Info } from './channel';

const INFO: Info = { name: 'test', protocol: VERSION, width: 2, height: 2, ws_port: 81, esphome_ui: false, features: [] };

/* The display, as the page reaches it: `socket` opens or fails after 1 s; `http` answers, fails after 3 s, or hangs */
class Display {
  socket: 'open' | 'fail' | 'silent' = 'open';
  http: 'answer' | 'fail' | 'hang' = 'answer';
  time = 0;
  sockets: FakeSocket[] = [];
  posts = 0;
  inFlight = 0;
  mostInFlight = 0;

  host(): ChannelHost {
    return {
      socket: () => {
        const socket = new FakeSocket(this);
        this.sockets.push(socket);
        return socket as unknown as WebSocket;
      },
      fetch: (_url, init) => {
        this.posts++;
        this.inFlight++;
        this.mostInFlight = Math.max(this.mostInFlight, this.inFlight);
        const done = () => this.inFlight--;
        return new Promise<Response>((resolve, reject) => {
          init.signal?.addEventListener('abort', () => { done(); reject(new Error('aborted')); });
          if (this.http === 'answer') setTimeout(() => { done(); resolve(new Response(new Uint8Array())); }, 100);
          else if (this.http === 'fail') setTimeout(() => { done(); reject(new TypeError('failed')); }, 3000);
        });
      },
      now: () => this.time,
    };
  }

  async advance(ms: number): Promise<void> {
    for (let left = ms; left > 0; left -= 100) {
      this.time += 100;
      mock.timers.tick(100);
      for (let i = 0; i < 5; i++) await new Promise((resolve) => setImmediate(resolve));
    }
  }
}

class FakeSocket {
  binaryType = '';
  readyState = 0;
  onopen: (() => void) | null = null;
  onmessage: ((event: { data: ArrayBuffer }) => void) | null = null;
  onclose: (() => void) | null = null;
  sent: Uint8Array[] = [];
  closed = false;

  constructor(private readonly display: Display) {
    const mode = display.socket;
    setTimeout(() => {
      if (mode === 'fail') {
        this.readyState = 3;
        this.onclose?.();
        return;
      }
      this.readyState = 1;
      this.onopen?.();
    }, 1000);
  }

  send(message: Uint8Array): void {
    this.sent.push(message);
    // A display that answers pings while it is there (not a silent one)
    if (message[1] === Type.PING && this.display.socket === 'open') {
      const pong = new Uint8Array(message);
      pong[1] = Type.PONG;
      setTimeout(() => this.onmessage?.({ data: pong.buffer }), 10);
    }
  }

  close(): void {
    this.closed = true;
    this.readyState = 3;
  }
}

function start(display: Display) {
  const channel = new Channel(INFO, display.host());
  const states: string[] = [];
  let connects = 0;
  channel.onState(() => { if (states.at(-1) !== channel.state) states.push(channel.state); });
  channel.onConnect(() => connects++);
  channel.start();
  return { channel, states, connects: () => connects };
}

test('a display away: offline for good, without going back and forth nor piling requests', async () => {
  mock.timers.enable({ apis: ['setTimeout', 'setInterval'] });
  try {
    const display = new Display();
    display.socket = 'fail';
    display.http = 'fail';
    const { channel, states, connects } = start(display);
    assert.equal(channel.send(Type.PING), false, 'nothing sent while connecting');
    await display.advance(180_000);
    assert.equal(channel.state, 'offline');
    assert.deepEqual(states, ['offline'], 'connecting, then offline once');
    assert.equal(connects(), 0);
    assert.equal(display.mostInFlight, 1, 'one request at a time');
    assert.ok(display.posts <= 180 / 5 + 1, `${display.posts} requests: one probe per ping at most`);
    // It comes back over HTTP only (a proxy): the fallback, the features told once
    display.http = 'answer';
    await display.advance(6000);
    assert.equal(channel.state, 'http');
    assert.equal(connects(), 1);
    // Then the WebSocket too: live at its next try
    display.socket = 'open';
    await display.advance(16_000);
    assert.equal(channel.state, 'live');
    assert.equal(connects(), 2);
  } finally {
    mock.timers.reset();
  }
});

test('the fallback: a request that hangs fails after its time, the ones behind it are dropped', async () => {
  mock.timers.enable({ apis: ['setTimeout', 'setInterval'] });
  try {
    const display = new Display();
    display.socket = 'fail';
    const { channel } = start(display);
    await display.advance(8000);  // three failed WebSockets (1 s each, 2 s apart), then a probe answered
    assert.equal(channel.state, 'http');
    display.http = 'hang';
    const before = display.posts;
    for (let i = 0; i < 20; i++) assert.equal(channel.send(Type.PING), true);
    await display.advance(POST_TIMEOUT_MS + 500);
    assert.equal(channel.state, 'offline');
    assert.equal(display.posts - before, 1, 'the 19 behind the one that hung are not sent');
    assert.equal(channel.send(Type.PING), false);
  } finally {
    mock.timers.reset();
  }
});

test('a WebSocket that goes silent is dropped after SILENCE_MS and opened again', async () => {
  mock.timers.enable({ apis: ['setTimeout', 'setInterval'] });
  try {
    const display = new Display();
    const { channel, connects } = start(display);
    await display.advance(1500);
    assert.equal(channel.state, 'live');
    assert.ok(channel.pongs >= 1);
    display.socket = 'silent';  // still open, answers nothing (power or Wi-Fi gone)
    await display.advance(SILENCE_MS + 6000);
    assert.ok(display.sockets[0].closed, 'the silent one is let go');
    assert.equal(channel.silent, true);
    assert.notEqual(channel.state, 'live');
    display.socket = 'open';
    await display.advance(5000);
    assert.equal(channel.state, 'live');
    assert.equal(channel.silent, false);
    assert.equal(connects(), 2);
    const pings = (channel as unknown as { pings: Map<number, number> }).pings;
    assert.ok(pings.size <= 1, 'no ping kept from the silent connection');
  } finally {
    mock.timers.reset();
  }
});

/* HELLO for a 2 x 2 display with these features: name, first and last type */
function hello(...features: [string, number, number][]): ArrayBuffer {
  const bytes = [VERSION, Type.HELLO, 0, 2, 0, 2, 0, features.length];
  for (const [name, first, last] of features) bytes.push(name.length, ...new TextEncoder().encode(name), first, last);
  return new Uint8Array(bytes).buffer;
}

test('HELLO: a feature numbered otherwise than the page is told, the others are not', async () => {
  mock.timers.enable({ apis: ['setTimeout', 'setInterval'] });
  try {
    const display = new Display();
    const { channel } = start(display);
    await display.advance(1500);
    assert.equal(channel.state, 'live');
    const socket = display.sockets[0];
    socket.onmessage?.({ data: hello(['paint', 16, 20], ['home', 24, 29], ['lights', 48, 50]) });
    assert.equal(channel.problem, null, 'the ranges of protocol.json; a feature the page does not know is left alone');
    socket.onmessage?.({ data: hello(['paint', 16, 20], ['storage', 33, 40]) });
    assert.match(channel.problem ?? '', /"storage" otherwise than this page \(33 to 40, here 32 to 39\)/);
  } finally {
    mock.timers.reset();
  }
});

test('a listener that throws: said in the console, the others of the message still get it', async () => {
  mock.timers.enable({ apis: ['setTimeout', 'setInterval'] });
  const error = console.error;
  const said: unknown[] = [];
  console.error = (...args: unknown[]) => said.push(args[0]);
  try {
    const display = new Display();
    const { channel } = start(display);
    await display.advance(1500);
    const got: number[] = [];
    channel.on(40, () => { throw new Error('cannot read it'); });
    channel.on(40, (payload) => got.push(payload[0]));
    display.sockets[0].onmessage?.({ data: new Uint8Array([VERSION, 40, 0, 9]).buffer });
    assert.deepEqual(got, [9]);
    assert.deepEqual(said, ['zilloscope: a listener of the web channel failed']);
  } finally {
    console.error = error;
    mock.timers.reset();
  }
});
