/* The web channel of the display (components/zilloscope_web/protocol.h): binary messages, version + type + request
   number + payload, over a WebSocket on its own port; over HTTP POST (/zilloscope/message) when the WebSocket cannot
   connect (a proxy, a browser that refuses it). The features listen to their types; a request (nextRequest) gets its
   number back in the answers and errors, what the display sends on its own has 0. A display of another protocol
   version (an older firmware, a page served by Vite against a real display) is told in `problem`. */

/* The display when the page is served by Vite in development against a real one (vite.config.ts); '' otherwise */
declare const __ZS_DEVICE__: string;

/* The protocol's numbers: generated from components/zilloscope_web/protocol.json, as the display's and the relay's */
import { ErrorCode, FEATURES, HEADER, MAX_MESSAGE, Type, VERSION } from '../../common/protocol';

export { ErrorCode, HEADER, MAX_MESSAGE, Type, VERSION };

/* What /zilloscope/info says of the display */
export interface Info {
  name: string;
  protocol: number;
  width: number;
  height: number;
  ws_port: number;
  ws_token?: string;  // to give in the WebSocket's address: web_server has a password, port 81 asks for this instead
  esphome_ui: boolean;
  gallery?: string;  // the add-on's gallery of the display (zilloscope_web gallery)
  home_entities?: string[];  // the entities the home tab drives, as web_server names them ("domain/name")
  features: string[];
  tabs?: ExtensionTab[];  // the tabs the compiled extensions bring (registry.py, Tab), absent without any
}

/* A tab an extension brings to the page, named by its extension (tabs.ts) */
export interface ExtensionTab {
  name: string;
  label: string;
  description?: string;
  volume?: string;  // shown only while this volume of the display's storage is there
  view?: string;  // the element of its module, /zilloscope/tabs/<name>.js
}

/* connecting: no channel yet; live: the WebSocket; http: the fallback (no message from the other browsers: the
   features ask again); offline: the display does not answer (a request over HTTP now and then, the WebSocket tried
   again: the state changes only when one of them gets an answer) */
export type ChannelState = 'connecting' | 'live' | 'http' | 'offline';

/* request: the number of the request it answers, 0 when the display sends it on its own */
type Listener = (payload: Uint8Array, request: number) => void;
type ErrorListener = (code: number, type: number, request: number) => void;

/* HELLO's features: after width u16, height u16, their count u8, each one's name (length u8, bytes), first and last
   type; a truncated list ends where it is cut */
export function helloFeatures(payload: Uint8Array): { name: string; first: number; last: number }[] {
  const features = [];
  let at = 5;
  for (let i = 0; i < (payload[4] ?? 0); i++) {
    const length = payload[at];
    if (length === undefined || at + 1 + length + 2 > payload.length) break;
    const name = new TextDecoder().decode(payload.subarray(at + 1, at + 1 + length));
    features.push({ name, first: payload[at + 1 + length], last: payload[at + 2 + length] });
    at += 3 + length;
  }
  return features;
}

/* What is wrong with this page and the display, to show: another protocol version, or another display */
export function versionProblem(display: number): string {
  return `This page speaks version ${VERSION} of the display's protocol, the display version ${display}: `
    + (display < VERSION ? 'update its firmware.' : 'reload the page.');
}

const WS_TRIES = 3;  // failed WebSocket connections before the fallback
const WS_RETRY_MS = 2000;
const WS_RETRY_FROM_HTTP_MS = 15000;  // on the fallback or offline, the WebSocket is tried again now and then
const PING_MS = 5000;
/* A WebSocket that brings nothing for this long (3 pings) is dropped: a display gone without closing it (power, Wi-Fi)
   leaves it open for minutes while TCP tries again */
export const SILENCE_MS = 15000;
/* A request of the fallback without an answer after this long has failed */
export const POST_TIMEOUT_MS = 4000;

/* What the channel uses of the browser: given otherwise by the tests */
export interface ChannelHost {
  socket(port: number, token?: string): WebSocket;
  fetch(url: string, init: RequestInit): Promise<Response>;
  now(): number;
}

const BROWSER: ChannelHost = {
  socket: (port, token) => new WebSocket(`ws://${__ZS_DEVICE__ || location.hostname}:${port}/ws`
    + (token ? `?token=${encodeURIComponent(token)}` : '')),
  fetch: (url, init) => fetch(url, init),
  now: () => performance.now(),
};
const OPEN = 1;  // WebSocket.OPEN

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

/* A listener that throws (a message it cannot read: a later version, a byte too many) is said in the console; the
   other listeners of the message still get it */
function safely(call: () => void): void {
  try {
    call();
  } catch (error) {
    console.error('zilloscope: a listener of the web channel failed', error);
  }
}

/* The messages of an answer of the fallback: each one after its length u16 */
export function unframe(bytes: Uint8Array): Uint8Array[] {
  const messages = [];
  for (let at = 0; at + 2 <= bytes.length;) {
    const length = bytes[at] | (bytes[at + 1] << 8);
    messages.push(bytes.subarray(at + 2, at + 2 + length));
    at += 2 + length;
  }
  return messages;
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
  /* The last WebSocket was dropped for its silence (SILENCE_MS): told until the display answers again */
  silent = false;

  private socket: WebSocket | null = null;
  private failures = 0;
  private listeners = new Map<number, Set<Listener>>();
  private errorListeners = new Set<ErrorListener>();
  private stateListeners = new Set<() => void>();
  private connectListeners = new Set<() => void>();
  private http = Promise.resolve();
  private probing = false;
  private pings = new Map<number, number>();
  private token = 0;
  private request = 0;
  private lastAnswer = 0;

  constructor(readonly info: Info, private readonly host: ChannelHost = BROWSER) {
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

  /* False when nothing was sent: the channel is not connected (the feature asks again at the next onConnect). A message
     over MAX_MESSAGE is a fault of the page: thrown, never sent (the display would close the channel) */
  send(type: number, payload: Uint8Array = new Uint8Array(), request = 0): boolean {
    const message = frame(type, payload, request);
    if (this.state === 'live' && this.socket?.readyState === OPEN) {
      this.socket.send(message);
      return true;
    }
    if (this.state === 'http') {
      this.post(message, false);
      return true;
    }
    return false;
  }

  private setState(state: ChannelState): void {
    if (state === this.state) return;
    this.state = state;
    for (const listener of this.stateListeners) listener();
    if (state === 'live' || state === 'http') for (const listener of this.connectListeners) listener();
  }

  private open(): void {
    const socket = this.host.socket(this.info.ws_port, this.info.ws_token);
    socket.binaryType = 'arraybuffer';
    let opened = false;
    socket.onopen = () => {
      opened = true;
      this.failures = 0;
      this.socket = socket;
      this.pings.clear();
      this.answered();
      socket.send(Uint8Array.of(VERSION, Type.HELLO_REQUEST, 0));
      this.setState('live');
      this.sendPing();
    };
    socket.onmessage = (event) => {
      this.answered();
      this.dispatch(new Uint8Array(event.data as ArrayBuffer));
    };
    socket.onclose = () => this.lost(socket, opened);
  }

  /* The WebSocket closed, or was dropped: tried again, the fallback after WS_TRIES failures in a row */
  private lost(socket: WebSocket, opened: boolean): void {
    if (this.socket === socket) this.socket = null;
    this.pings.clear();
    if (!opened) this.failures++;
    if (this.state === 'http' || this.state === 'offline') {
      setTimeout(() => this.open(), WS_RETRY_FROM_HTTP_MS);
    } else if (this.failures >= WS_TRIES) {
      // The fallback, once the display answered over HTTP; offline otherwise
      this.setState('connecting');
      this.probe();
      setTimeout(() => this.open(), WS_RETRY_FROM_HTTP_MS);
    } else {
      this.setState('connecting');
      setTimeout(() => this.open(), WS_RETRY_MS);
    }
  }

  /* A WebSocket that stays open but brings nothing: let go at once (its close may wait for TCP), tried again */
  private drop(socket: WebSocket): void {
    socket.onopen = socket.onmessage = socket.onclose = null;
    socket.close();
    this.silent = true;
    this.lost(socket, true);
  }

  private answered(): void {
    this.lastAnswer = this.host.now();
    if (this.silent) {
      this.silent = false;
      for (const listener of this.stateListeners) listener();
    }
  }

  /* A ping over HTTP, while connecting or offline: its answer takes the fallback. One at a time */
  private probe(): void {
    if (this.probing) return;
    this.probing = true;
    this.post(this.pingMessage(), true);
  }

  /* The fallback: one request at a time, in order, each within POST_TIMEOUT_MS; the answers come framed (length u16,
     then the message). A request whose turn comes once the channel left the fallback is dropped (the features ask
     again when it is back), so that none pile up while the display is away */
  private post(message: Uint8Array, probe: boolean): void {
    this.http = this.http.then(async () => {
      if (!probe && this.state !== 'http') return;
      const abort = new AbortController();
      const timer = setTimeout(() => abort.abort(), POST_TIMEOUT_MS);
      try {
        // A type the device's server leaves alone: without one, or as a form, it reads no body (400)
        const response = await this.host.fetch('/zilloscope/message', {
          method: 'POST',
          headers: { 'Content-Type': 'application/octet-stream' },
          body: message as BodyInit,
          signal: abort.signal,
        });
        if (!response.ok) throw new Error(String(response.status));
        const bytes = new Uint8Array(await response.arrayBuffer());
        this.answered();
        for (const answer of unframe(bytes)) this.dispatch(answer);
        if (this.state === 'connecting' || this.state === 'offline') this.setState('http');
      } catch {
        if (this.state === 'http' || this.state === 'connecting') this.setState('offline');
      } finally {
        clearTimeout(timer);
        if (probe) this.probing = false;
      }
    });
  }

  /* Every PING_MS: a ping on the WebSocket or the fallback, a probe when offline; a silent WebSocket dropped */
  private sendPing(): void {
    const now = this.host.now();
    for (const [token, sent] of this.pings) if (now - sent > SILENCE_MS) this.pings.delete(token);
    if (this.state === 'offline') {
      this.probe();
    } else if (this.state === 'live' && this.socket && now - this.lastAnswer > SILENCE_MS) {
      this.drop(this.socket);
    } else if (this.state === 'live' || this.state === 'http') {
      this.send(Type.PING, this.pingPayload());
    }
  }

  private pingPayload(): Uint8Array {
    const token = ++this.token >>> 0;
    this.pings.set(token, this.host.now());
    const payload = new Uint8Array(4);
    new DataView(payload.buffer).setUint32(0, token, true);
    return payload;
  }

  private pingMessage(): Uint8Array {
    return frame(Type.PING, this.pingPayload());
  }

  private setProblem(problem: string): void {
    if (this.problem === problem) return;
    this.problem = problem;
    for (const listener of this.stateListeners) listener();
  }

  /* HELLO: the display's size, as /zilloscope/info gave it, else it changed since the page was loaded; each
     feature's types, as this page numbers them (protocol.json), else they would go to another feature */
  private hello(payload: Uint8Array): void {
    if (payload.length < 4) return;
    const width = payload[0] | (payload[1] << 8), height = payload[2] | (payload[3] << 8);
    if (width !== this.info.width || height !== this.info.height) {
      this.setProblem(`The display is now ${width} × ${height}: reload the page.`);
      return;
    }
    const moved = helloFeatures(payload).find(({ name, first, last }) =>
      FEATURES[name] !== undefined && (FEATURES[name][0] !== first || FEATURES[name][1] !== last));
    if (moved)
      this.setProblem(`The display numbers the messages of "${moved.name}" otherwise than this page ` +
                      `(${moved.first} to ${moved.last}, here ${FEATURES[moved.name][0]} to ` +
                      `${FEATURES[moved.name][1]}): update its firmware, or the page.`);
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
        this.ping = this.host.now() - sent;
        this.pongs++;
        for (const listener of this.stateListeners) listener();
      }
    } else if (type === Type.ERROR && payload.length >= 2) {
      for (const listener of this.errorListeners) safely(() => listener(payload[0], payload[1], request));
    } else {
      for (const listener of this.listeners.get(type) ?? []) safely(() => listener(payload, request));
    }
  }
}
