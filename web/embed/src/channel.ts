/* The web channel of the display (components/zilloscope_web/protocol.h): binary messages, version + type + request
   number + payload, over a WebSocket on its own port; over HTTP POST (/zilloscope/message) when the WebSocket cannot
   connect (a proxy, a browser that refuses it). The features listen to their types; a request (nextRequest) gets its
   number back in the answers and errors, what the display sends on its own has 0. A display of another protocol
   version (an older firmware, a page served by Vite against a real display) is told in `problem`. */

/* The display when the page is served by Vite in development against a real one (vite.config.ts); '' otherwise */
declare const __ZS_DEVICE__: string;

export const VERSION = 2;
/* version, type, request number */
export const HEADER = 3;
/* The longest message the display reads (kWebMaxMessage): over it, it answers TOO_LONG and closes the WebSocket */
export const MAX_MESSAGE = 1024;
export const Type = { HELLO: 1, HELLO_REQUEST: 2, PING: 3, PONG: 4, ERROR: 5 } as const;
export const ErrorCode = { TRUNCATED: 1, VERSION: 2, UNKNOWN_TYPE: 3, TOO_LONG: 4, REFUSED: 5, BUSY: 6 } as const;

/* What /zilloscope/info says of the display */
export interface Info {
  name: string;
  protocol: number;
  width: number;
  height: number;
  ws_port: number;
  esphome_ui: boolean;
  gallery?: string;  // the add-on's gallery of the display (zilloscope_web gallery)
  home_entities?: string[];  // the entities the home tab drives, as web_server names them ("domain/name")
  features: string[];
}

/* connecting: no channel yet; live: the WebSocket; http: the fallback (no message from the other browsers: the
   features ask again); offline: the display does not answer */
export type ChannelState = 'connecting' | 'live' | 'http' | 'offline';

/* request: the number of the request it answers, 0 when the display sends it on its own */
type Listener = (payload: Uint8Array, request: number) => void;
type ErrorListener = (code: number, type: number, request: number) => void;

/* What is wrong with this page and the display, to show: another protocol version, or another display */
export function versionProblem(display: number): string {
  return `This page speaks version ${VERSION} of the display's protocol, the display version ${display}: `
    + (display < VERSION ? 'update its firmware.' : 'reload the page.');
}

const WS_TRIES = 3;  // failed WebSocket connections before the fallback
const WS_RETRY_MS = 2000;
const WS_RETRY_FROM_HTTP_MS = 15000;  // on the fallback, the WebSocket is tried again now and then
const PING_MS = 5000;

/* A message of the channel: header, then payload; throws a RangeError over MAX_MESSAGE */
export function frame(type: number, payload: Uint8Array, request = 0): Uint8Array<ArrayBuffer> {
  if (HEADER + payload.length > MAX_MESSAGE)
    throw new RangeError(`a message of ${HEADER + payload.length} bytes (type ${type}): ${MAX_MESSAGE} at most`);
  const message = new Uint8Array(HEADER + payload.length);
  message[0] = VERSION;
  message[1] = type;
  message[2] = request;
  message.set(payload, HEADER);
  return message;
}

export async function loadInfo(): Promise<Info> {
  const response = await fetch('/zilloscope/info', { cache: 'no-store' });
  if (!response.ok) throw new Error(`/zilloscope/info: ${response.status}`);
  return response.json();
}

export class Channel {
  state: ChannelState = 'connecting';
  /* Round trip of the last ping, ms; pongs: how many came back (the header's heart beats at each) */
  ping: number | null = null;
  pongs = 0;
  /* Why the page cannot work with the display, or null */
  problem: string | null = null;

  private socket: WebSocket | null = null;
  private failures = 0;
  private listeners = new Map<number, Set<Listener>>();
  private errorListeners = new Set<ErrorListener>();
  private stateListeners = new Set<() => void>();
  private connectListeners = new Set<() => void>();
  private http = Promise.resolve();
  private pings = new Map<number, number>();
  private token = 0;
  private request = 0;

  constructor(readonly info: Info) {
    if (info.protocol !== VERSION) this.problem = versionProblem(info.protocol);
  }

  start(): void {
    this.open();
    setInterval(() => this.sendPing(), PING_MS);
  }

  /* A feature's types: its listener gets each payload; returns the way to stop listening */
  on(type: number, listener: Listener): () => void {
    let set = this.listeners.get(type);
    if (!set) this.listeners.set(type, (set = new Set()));
    set.add(listener);
    return () => set.delete(listener);
  }
  onError(listener: ErrorListener): () => void {
    this.errorListeners.add(listener);
    return () => this.errorListeners.delete(listener);
  }
  onState(listener: () => void): () => void {
    this.stateListeners.add(listener);
    return () => this.stateListeners.delete(listener);
  }
  /* Each time the channel is ready again (a new connection, or the fallback taken): a feature asks for its state */
  onConnect(listener: () => void): () => void {
    this.connectListeners.add(listener);
    if (this.state === 'live' || this.state === 'http') listener();
    return () => this.connectListeners.delete(listener);
  }

  /* A number for a request, 1 to 255, to send it with and to know its answer by */
  nextRequest(): number {
    this.request = this.request % 255 + 1;
    return this.request;
  }

  /* A message over MAX_MESSAGE is a fault of the page: thrown, never sent (the display would close the channel) */
  send(type: number, payload: Uint8Array = new Uint8Array(), request = 0): void {
    const message = frame(type, payload, request);
    if (this.state === 'live' && this.socket?.readyState === WebSocket.OPEN) this.socket.send(message);
    else if (this.state === 'http') this.post(message);
  }

  private setState(state: ChannelState): void {
    if (state === this.state) return;
    this.state = state;
    for (const listener of this.stateListeners) listener();
    if (state === 'live' || state === 'http') for (const listener of this.connectListeners) listener();
  }

  private open(): void {
    const socket = new WebSocket(`ws://${__ZS_DEVICE__ || location.hostname}:${this.info.ws_port}/ws`);
    socket.binaryType = 'arraybuffer';
    let opened = false;
    socket.onopen = () => {
      opened = true;
      this.failures = 0;
      this.socket = socket;
      socket.send(Uint8Array.of(VERSION, Type.HELLO_REQUEST, 0));
      this.setState('live');
      this.sendPing();
    };
    socket.onmessage = (event) => this.dispatch(new Uint8Array(event.data as ArrayBuffer));
    socket.onclose = () => {
      if (this.socket === socket) this.socket = null;
      if (!opened) this.failures++;
      if (this.state === 'http') {
        setTimeout(() => this.open(), WS_RETRY_FROM_HTTP_MS);
      } else if (this.failures >= WS_TRIES) {
        this.setState('http');
        setTimeout(() => this.open(), WS_RETRY_FROM_HTTP_MS);
      } else {
        this.setState('connecting');
        setTimeout(() => this.open(), WS_RETRY_MS);
      }
    };
  }

  /* The fallback: one message per request, in order; the answers come framed (length u16, then the message) */
  private post(message: Uint8Array): void {
    this.http = this.http.then(async () => {
      try {
        // A type the device's server leaves alone: without one, or as a form, it reads no body (400)
        const response = await fetch('/zilloscope/message', {
          method: 'POST',
          headers: { 'Content-Type': 'application/octet-stream' },
          body: message as BodyInit,
        });
        if (!response.ok) throw new Error(String(response.status));
        const bytes = new Uint8Array(await response.arrayBuffer());
        for (let at = 0; at + 2 <= bytes.length;) {
          const length = bytes[at] | (bytes[at + 1] << 8);
          this.dispatch(bytes.subarray(at + 2, at + 2 + length));
          at += 2 + length;
        }
        if (this.state === 'offline') this.setState('http');
      } catch {
        if (this.state === 'http') this.setState('offline');
        setTimeout(() => { if (this.state === 'offline') this.setState('http'); }, WS_RETRY_MS);
      }
    });
  }

  private sendPing(): void {
    if (this.state !== 'live' && this.state !== 'http') return;
    const token = ++this.token >>> 0;
    this.pings.set(token, performance.now());
    const payload = new Uint8Array(4);
    new DataView(payload.buffer).setUint32(0, token, true);
    this.send(Type.PING, payload);
  }

  private setProblem(problem: string): void {
    if (this.problem === problem) return;
    this.problem = problem;
    for (const listener of this.stateListeners) listener();
  }

  /* HELLO: the display's size, as /zilloscope/info gave it; else it changed since the page was loaded */
  private hello(payload: Uint8Array): void {
    if (payload.length < 4) return;
    const width = payload[0] | (payload[1] << 8), height = payload[2] | (payload[3] << 8);
    if (width !== this.info.width || height !== this.info.height)
      this.setProblem(`The display is now ${width} × ${height}: reload the page.`);
  }

  private dispatch(message: Uint8Array): void {
    if (message.length === 0) return;
    if (message[0] !== VERSION) {
      this.setProblem(versionProblem(message[0]));
      return;
    }
    if (message.length < HEADER) return;
    const type = message[1];
    const request = message[2];
    const payload = message.subarray(HEADER);
    if (type === Type.HELLO) {
      this.hello(payload);
    } else if (type === Type.PONG && payload.length >= 4) {
      const token = new DataView(payload.buffer, payload.byteOffset, 4).getUint32(0, true);
      const sent = this.pings.get(token);
      this.pings.delete(token);
      if (sent !== undefined) {
        this.ping = performance.now() - sent;
        this.pongs++;
        for (const listener of this.stateListeners) listener();
      }
    } else if (type === Type.ERROR && payload.length >= 2) {
      for (const listener of this.errorListeners) listener(payload[0], payload[1], request);
    } else {
      for (const listener of this.listeners.get(type) ?? []) listener(payload, request);
    }
  }
}
