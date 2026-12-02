/* The drawing of the paint feature as this browser sees it, kept the same as the display's
   (components/zilloscope_mode_paint/paint_feature.h): the page draws its operations on its copy at once, then sends
   them in batches, one batch in flight (OPS, answered by ACK); it draws the batches of the other browsers (DRAWN).
   It asks for the whole drawing (CANVAS) when it connects, after a refused or lost batch, and when it drew while
   another browser did (the two may have crossed: the display's order wins). Without a DOM: the view gives it a link
   and the time. */
import { Canvas, apply } from '../../../common/paint';
import { batches, concat } from './encode';

export const Type = { OPS: 16, ACK: 17, CANVAS_REQUEST: 18, CANVAS: 19, DRAWN: 20 } as const;

/* A batch not acknowledged, or a drawing asked for and not come, after this long is taken as lost (a fallback request
   gone wrong, a closing connection, an answer the display could not send) */
const LOST_MS = 4000;

export interface Link {
  send(type: number, payload?: Uint8Array): void | boolean;
}

export class PaintSession {
  canvas: Canvas;
  /* Called when the drawing changed (to draw it again) */
  onchange: () => void = () => {};

  private queue: Uint8Array[] = [];
  private inFlight: { seq: number; ops: Uint8Array[]; at: number } | null = null;
  private seq = 0;
  /* Waiting for CANVAS: the operations drawn since the request, drawn again on the drawing that comes */
  private awaiting: Uint8Array[] | null = null;
  private awaitingSince = 0;
  private crossed = false;

  constructor(width: number, height: number, private readonly link: Link, private readonly now: () => number) {
    this.canvas = new Canvas(width, height);
  }

  /* Nothing to send nor waited for */
  get idle(): boolean {
    return !this.inFlight && this.queue.length === 0 && !this.awaiting;
  }

  /* Bytes sent in batches, for the status line */
  sent = 0;

  /* The channel (re)connected: the drawing is asked for, the batch in flight is sent again (operations are opaque:
     drawing one twice changes nothing) */
  connected(): void {
    if (this.inFlight) {
      this.queue.unshift(...this.inFlight.ops);
      this.inFlight = null;
    }
    this.requestCanvas();
    this.flush();
  }

  requestCanvas(): void {
    this.awaiting = [...(this.inFlight?.ops ?? []), ...this.queue];
    this.awaitingSince = this.now();
    this.crossed = false;
    this.link.send(Type.CANVAS_REQUEST);
  }

  /* Operations drawn by this browser: on its copy now, on the display when their turn comes */
  draw(ops: Uint8Array[]): void {
    if (ops.length === 0) return;
    for (const op of ops) apply(this.canvas, op);
    this.queue.push(...ops);
    this.awaiting?.push(...ops);
    this.onchange();
    this.flush();
  }

  /* A message of the feature's types */
  receive(type: number, payload: Uint8Array): void {
    const view = new DataView(payload.buffer, payload.byteOffset, payload.byteLength);
    if (type === Type.ACK && payload.length >= 2) {
      if (this.inFlight && view.getUint16(0, true) === this.inFlight.seq) {
        this.inFlight = null;
        this.flush();
        if (this.idle && this.crossed) this.requestCanvas();
      }
    } else if (type === Type.DRAWN) {
      if (!apply(this.canvas, payload)) return;
      if (this.inFlight || this.queue.length) this.crossed = true;
      this.onchange();
    } else if (type === Type.CANVAS && payload.length >= 4) {
      const width = view.getUint16(0, true), height = view.getUint16(2, true);
      if (width !== this.canvas.width || height !== this.canvas.height || payload.length < 4 + width * height * 3) return;
      this.canvas.data.set(payload.subarray(4, 4 + width * height * 3));
      for (const op of this.awaiting ?? []) apply(this.canvas, op);
      this.awaiting = null;
      this.onchange();
    }
  }

  /* The display refused a message of the feature: a batch (no paint mode?) is dropped, the drawing asked again */
  refused(): void {
    this.inFlight = null;
    this.queue = [];
    this.requestCanvas();
  }

  /* To call now and then: a batch lost is sent again, with a fresh drawing; a drawing that did not come is asked again
     (the operations it waits for would pile up, and the page would never be idle) */
  tick(): void {
    if (this.inFlight && this.now() - this.inFlight.at > LOST_MS) this.connected();
    else if (this.awaiting && this.now() - this.awaitingSince > LOST_MS) this.requestCanvas();
  }

  private flush(): void {
    if (this.inFlight || this.queue.length === 0) return;
    const [first] = batches(this.queue);
    this.queue.splice(0, first.length);
    this.seq = (this.seq + 1) & 0xffff;
    this.inFlight = { seq: this.seq, ops: first, at: this.now() };
    const body = concat(first);
    const payload = new Uint8Array(2 + body.length);
    payload[0] = this.seq & 0xff;
    payload[1] = this.seq >> 8;
    payload.set(body, 2);
    this.sent += payload.length;
    this.link.send(Type.OPS, payload);
  }
}
