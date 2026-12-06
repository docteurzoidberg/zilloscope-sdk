/* The card's link to a simulated device's page (option `simulator:`, web/simulator/server): its WebSocket brings the
   test bench's catalog, the definitions tried there (from any page or card), the shifted clock, and the stream frames
   of its built-in sources. Several addresses are tried together, the first to open is kept: the PC's browser may not
   reach WSL by the PC's own address. A live effect's snapshot and values come the same way. Tested with a fake WebSocket (simulator-link.test.ts). */
import { NO_CLOCK_SHIFT, type Catalog, type ClockShift, type LabDefinition, type PageMessage,
  type ServerMessage } from '../simulator/shared/messages.js';
import { liveFromText } from '../common/live-cache.js';

export interface SimulatorEvents {
  /* The simulator described itself (at the connection, after a restart or "back to the YAML"): its project, its
     catalog, and the definitions it applies (`lab`, all of them) */
  described(base: string, project: string, catalog: Catalog | undefined): void;
  /* One definition more */
  defined(definition: LabDefinition): void;
  clock(clock: ClockShift): void;
  /* A frame of the simulated device's stream */
  frame(frame: Uint8Array): void;
  /* A message of its live feature (common/live-cache.ts), for the mirror */
  live(message: Uint8Array): void;
}

const RETRY_MS = 3000;

export class SimulatorLink {
  /* What the simulator applies now */
  lab: LabDefinition[] = [];
  clock: ClockShift = NO_CLOCK_SHIFT;

  private socket?: WebSocket;
  private tries: WebSocket[] = [];
  private retry?: ReturnType<typeof setTimeout>;
  private readonly bases: string[];

  constructor(option: string | string[] | undefined, private readonly events: SimulatorEvents) {
    this.bases = (Array.isArray(option) ? option : option ? [option] : []).map((b) => b.replace(/\/+$/, ''));
  }

  get configured(): boolean {
    return this.bases.length > 0;
  }

  /* Every address at once; the first that opens is kept, the others closed. A round left behind (closed meanwhile) is
     ignored, one that opens late is closed. */
  open(): void {
    if (!this.bases.length || this.socket || this.tries.length) return;
    clearTimeout(this.retry);
    const tries = this.tries = this.bases.map((b) => new WebSocket(`${b.replace(/^http/, 'ws')}/ws`));
    let settled = false, failed = 0;
    tries.forEach((socket, i) => {
      socket.onopen = () => {
        if (settled || this.tries !== tries) { socket.close(); return; }
        settled = true;
        this.tries = [];
        tries.forEach((other) => { if (other !== socket) other.close(); });
        this.use(socket, this.bases[i]);
      };
      socket.onerror = () => {
        if (this.tries !== tries || settled || ++failed < tries.length) return;
        this.tries = [];
        this.retry = setTimeout(() => this.open(), RETRY_MS);
      };
    });
  }

  close(): void {
    clearTimeout(this.retry);
    this.retry = undefined;
    for (const socket of this.tries) socket.close();
    this.tries = [];
    const socket = this.socket;
    this.socket = undefined;
    socket?.close();
  }

  send(message: PageMessage): void {
    if (this.socket?.readyState === WebSocket.OPEN) this.socket.send(JSON.stringify(message));
  }

  private use(socket: WebSocket, base: string): void {
    this.socket = socket;
    socket.onerror = null;
    socket.binaryType = 'arraybuffer';
    socket.onmessage = (event) => {
      if (event.data instanceof ArrayBuffer) {
        this.events.frame(new Uint8Array(event.data));
        return;
      }
      let message: ServerMessage;
      try {
        message = JSON.parse(String(event.data)) as ServerMessage;
      } catch {
        return;
      }
      if (message.t === 'describe') {
        this.lab = message.lab ?? [];
        this.clock = message.clock ?? NO_CLOCK_SHIFT;  // a simulator older than the clock shift sends none
        this.events.described(base, message.description.project, message.description.catalog);
      } else if (message.t === 'clock') {
        this.clock = message.clock;
        this.events.clock(this.clock);
      } else if (message.t === 'live') {
        this.events.live(liveFromText(message.data));
      } else if (message.t === 'lab') {
        const d = message.definition;
        this.lab = [...this.lab.filter((x) => x.kind !== d.kind || x.name !== d.name), d];
        this.events.defined(d);
      }
    };
    socket.onclose = () => {
      if (this.socket !== socket) return;
      this.socket = undefined;
      this.retry = setTimeout(() => this.open(), RETRY_MS);
    };
  }
}
