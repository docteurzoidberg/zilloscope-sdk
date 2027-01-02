/* Several browsers drawing at once on one display: each session ends with the display's drawing, whatever the order
   their messages cross in. The display is played here as paint_feature.cpp does it: a batch drawn at once, ACK to
   its sender, DRAWN to the others, CANVAS on request. */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { Canvas, apply, type Point } from 'zilloscope/common/paint';
import { strokeOps } from './encode';
import { PaintSession, Type } from './session';

const W = 35, H = 25;

class Display {
  canvas = new Canvas(W, H);
  /* Messages on their way, delivered one at a time in an order the test picks */
  toDisplay: { from: number; type: number; payload: Uint8Array }[] = [];
  toClient = new Map<number, { type: number; payload: Uint8Array }[]>();
  sessions = new Map<number, PaintSession>();
  dropNext = false;
  time = 0;

  join(id: number): PaintSession {
    this.toClient.set(id, []);
    const session = new PaintSession(W, H, { send: (type, payload = new Uint8Array()) => {
      if (this.dropNext) {
        this.dropNext = false;
        return;
      }
      this.toDisplay.push({ from: id, type, payload });
    } }, () => this.time);
    this.sessions.set(id, session);
    session.connected();
    return session;
  }

  private handle({ from, type, payload }: { from: number; type: number; payload: Uint8Array }): void {
    if (type === Type.OPS) {
      const batch = payload.subarray(2);
      assert.ok(apply(this.canvas, batch), 'the display refused a batch');
      this.toClient.get(from)!.push({ type: Type.ACK, payload: payload.subarray(0, 2) });
      for (const [id, queue] of this.toClient) if (id !== from) queue.push({ type: Type.DRAWN, payload: batch });
    } else if (type === Type.CANVAS_REQUEST) {
      const out = new Uint8Array(4 + W * H * 3);
      new DataView(out.buffer).setUint16(0, W, true);
      new DataView(out.buffer).setUint16(2, H, true);
      out.set(this.canvas.data, 4);
      this.toClient.get(from)!.push({ type: Type.CANVAS, payload: out });
    }
  }

  /* Delivers one message somewhere, at random; false when nothing is on its way */
  step(random: () => number): boolean {
    const queues = [...this.toClient.entries()].filter(([, q]) => q.length);
    const choices = queues.length + (this.toDisplay.length ? 1 : 0);
    if (choices === 0) return false;
    const pick = Math.floor(random() * choices);
    if (pick === queues.length) this.handle(this.toDisplay.shift()!);
    else {
      const [id, queue] = queues[pick];
      const message = queue.shift()!;
      this.sessions.get(id)!.receive(message.type, message.payload);
    }
    return true;
  }

  settle(random: () => number): void {
    for (let i = 0; i < 100000 && this.step(random); i++);
  }
}

function lcg(seed: number) {
  return () => ((seed = (seed * 1103515245 + 12345) >>> 0) >>> 8) / (1 << 24);
}

function scribble(random: () => number, n: number): Point[] {
  const points: Point[] = [];
  for (let i = 0; i < n; i++) points.push([Math.floor(random() * W), Math.floor(random() * H)]);
  return points;
}

test('three browsers drawing at once end with the display\'s drawing', () => {
  for (let seed = 1; seed <= 40; seed++) {
    const random = lcg(seed);
    const display = new Display();
    const sessions = [display.join(1), display.join(2), display.join(3)];
    for (let round = 0; round < 30; round++) {
      const who = sessions[Math.floor(random() * 3)];
      const color = [Math.floor(random() * 256), Math.floor(random() * 256), 255] as [number, number, number];
      who.draw(strokeOps(1 + Math.floor(random() * 4), color, scribble(random, 1 + Math.floor(random() * 6))));
      for (let k = Math.floor(random() * 4); k > 0; k--) display.step(random);
    }
    display.settle(random);
    for (const session of sessions) {
      assert.ok(session.idle, `seed ${seed}: a session still busy`);
      assert.deepEqual(session.canvas.data, display.canvas.data, `seed ${seed}: a browser differs from the display`);
    }
  }
});

test('a browser that joins late gets the drawing', () => {
  const random = lcg(7);
  const display = new Display();
  const first = display.join(1);
  first.draw(strokeOps(3, [255, 0, 0], scribble(random, 20)));
  display.settle(random);
  const late = display.join(2);
  display.settle(random);
  assert.deepEqual(late.canvas.data, display.canvas.data);
});

test('a lost batch is sent again', () => {
  const random = lcg(9);
  const display = new Display();
  const session = display.join(1);
  display.settle(random);
  display.dropNext = true;
  session.draw(strokeOps(2, [0, 255, 0], scribble(random, 5)));
  display.settle(random);
  assert.ok(!session.idle, 'waiting for the lost batch');
  display.time += 5000;
  session.tick();
  display.settle(random);
  assert.ok(session.idle);
  assert.deepEqual(display.canvas.data, session.canvas.data);
});

test('a drawing asked for and never come is asked again, and the page gets idle', () => {
  let time = 0;
  const sent: number[] = [];
  const session = new PaintSession(W, H, { send: (type) => { sent.push(type); } }, () => time);
  session.connected();
  assert.deepEqual(sent, [Type.CANVAS_REQUEST]);
  time = 3000;
  session.tick();
  assert.equal(sent.length, 1, 'not before LOST_MS');
  time = 4500;
  session.tick();
  assert.deepEqual(sent, [Type.CANVAS_REQUEST, Type.CANVAS_REQUEST]);
  const canvas = new Uint8Array(4 + W * H * 3);
  canvas.set([W, 0, H, 0]);
  session.receive(Type.CANVAS, canvas);
  assert.ok(session.idle);
});
