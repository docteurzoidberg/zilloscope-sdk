/* A WebSocket for the card's tests: records what is sent, opens, receives and closes when the test says so. Installed
   as the global WebSocket by install(). */
export class FakeSocket {
  static readonly CONNECTING = 0;
  static readonly OPEN = 1;
  static readonly CLOSING = 2;
  static readonly CLOSED = 3;
  static all: FakeSocket[] = [];

  readyState = FakeSocket.CONNECTING;
  binaryType = 'blob';
  sent: string[] = [];
  closed = false;
  onopen: (() => void) | null = null;
  onmessage: ((event: { data: unknown }) => void) | null = null;
  onclose: (() => void) | null = null;
  onerror: (() => void) | null = null;
  private readonly listeners: Record<string, (() => void)[]> = {};

  constructor(readonly url: string) {
    FakeSocket.all.push(this);
  }

  addEventListener(type: string, listener: () => void): void {
    (this.listeners[type] ??= []).push(listener);
  }

  send(data: string): void {
    this.sent.push(data);
  }

  /* Closed by the card: its onclose comes later, as in a browser (a test calls drop() for it) */
  close(): void {
    this.closed = true;
    this.readyState = FakeSocket.CLOSED;
  }

  /* ---- the test's side */

  open(): void {
    this.readyState = FakeSocket.OPEN;
    this.onopen?.();
    for (const listener of this.listeners.open ?? []) listener();
  }

  receive(data: string | Uint8Array): void {
    this.onmessage?.({ data: typeof data === 'string' ? data : data.slice().buffer });
  }

  fail(): void {
    this.onerror?.();
    this.drop();
  }

  drop(): void {
    this.readyState = FakeSocket.CLOSED;
    this.onclose?.();
  }

  static install(): void {
    FakeSocket.all = [];
    (globalThis as unknown as { WebSocket: unknown }).WebSocket = FakeSocket;
  }

  static to(url: string): FakeSocket[] {
    return FakeSocket.all.filter((s) => s.url === url);
  }
}
