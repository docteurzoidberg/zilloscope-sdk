/* The display's logs in a tab of their own: the `log` events of ESPHome's web_server (/events, an EventSource), as
   its own interface shows them, in the page's look. Each line comes as "<colour>[L][tag:line]: message<reset>", the
   colour of its level (logs.ts); a message of several lines keeps them. The source is open only while the tab is shown (each
   one takes a connection of the display); the lines stay, a marker tells where some may be missing. Lines arriving
   fast (a verbose level, a loop logging) are added once a frame, the list drawn by key: only the new lines are. */
import { LitElement, css, html, nothing } from 'lit';
import { repeat } from 'lit/directives/repeat.js';

import { icons } from '../icons';
import { parseLog, type LogLine } from '../logs';
import { theme } from '../style';

interface Line extends LogLine {
  when: string;  // when the page received it (the display's own log lines carry no time)
  id?: number;  // its key in the list
}

const LEVELS = [
  { level: 'e', label: 'Error' }, { level: 'w', label: 'Warning' }, { level: 'i', label: 'Info' },
  { level: 'c', label: 'Config' }, { level: 'd', label: 'Debug' }, { level: 'v', label: 'Verbose' },
] as const;
const MAX_LINES = 2000;
const now = () => new Date().toTimeString().slice(0, 8);

export class LogsView extends LitElement {
  static properties = {
    active: { type: Boolean },
    lines: { state: true },
    muted: { state: true },
    filter: { state: true },
    paused: { state: true },
    connected: { state: true },
  };

  declare active: boolean;
  declare lines: Line[];
  declare muted: Set<string>;  // the levels not shown
  declare filter: string;
  declare paused: boolean;
  declare connected: boolean;
  private source?: EventSource;
  private held: Line[] = [];  // the lines received while paused
  private follow = true;  // the list stays at its end while the user does not scroll up
  private incoming: Line[] = [];  // received since the last frame
  private flushing = 0;
  private nextId = 0;
  /* The lines shown, computed again only when the lines, the levels or the filter changed */
  private shownFor?: { lines: Line[]; muted: Set<string>; filter: string; version: number; shown: Line[] };
  private version = 0;  // the lines changed in place

  constructor() {
    super();
    this.active = false;
    this.lines = [];
    this.muted = new Set();
    this.filter = '';
    this.paused = false;
    this.connected = false;
  }

  updated(changed: Map<string, unknown>): void {
    if (changed.has('active')) {
      if (this.active) this.open();
      else this.close();
    }
    if (this.follow) {
      const list = this.renderRoot.querySelector('.list');
      if (list) list.scrollTop = list.scrollHeight;
    }
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.close();
    cancelAnimationFrame(this.flushing);
    this.flushing = 0;
  }

  private open(): void {
    if (this.source) return;
    if (this.lines.length) this.add([{ when: now(), level: '', tag: '', text: 'reconnected: the lines of the meantime are missing' }]);
    const source = new EventSource('/events');
    source.onopen = () => (this.connected = true);
    source.onerror = () => (this.connected = false);  // EventSource connects again by itself
    source.addEventListener('log', (event) => {
      const line = parseLog((event as MessageEvent<string>).data);
      if (line) this.add([{ when: now(), ...line }]);
    });
    this.source = source;
  }

  private close(): void {
    this.source?.close();
    this.source = undefined;
    this.connected = false;
  }

  /* Lines received: added at the next frame, with the others of the frame */
  private add(lines: Line[]): void {
    for (const line of lines) line.id = this.nextId++;
    if (this.paused) {
      this.held.push(...lines);
      if (this.held.length > MAX_LINES) this.held.splice(0, this.held.length - MAX_LINES);
      return;
    }
    this.incoming.push(...lines);
    if (this.incoming.length > MAX_LINES) this.incoming.splice(0, this.incoming.length - MAX_LINES);
    this.flushing ||= requestAnimationFrame(() => this.flush());
  }

  private flush(): void {
    this.flushing = 0;
    if (!this.incoming.length) return;
    const lines = this.lines;
    lines.push(...this.incoming);
    this.incoming = [];
    if (lines.length > MAX_LINES) lines.splice(0, lines.length - MAX_LINES);
    this.version++;
    this.requestUpdate('lines');
  }

  private togglePause(): void {
    this.paused = !this.paused;
    if (!this.paused && this.held.length) {
      const held = this.held;
      this.held = [];
      this.add(held);
    }
  }

  private toggleLevel(level: string): void {
    const hidden = new Set(this.muted);
    if (!hidden.delete(level)) hidden.add(level);
    this.muted = hidden;
  }

  private get shown(): Line[] {
    const { lines, muted, filter, version } = this;
    const last = this.shownFor;
    if (last && last.lines === lines && last.muted === muted && last.filter === filter && last.version === version)
      return last.shown;
    const text = filter.toLowerCase();
    const shown = !text && !muted.size ? lines
      : lines.filter((l) => (!l.level || !muted.has(l.level)) && (!text || `${l.tag} ${l.text}`.toLowerCase().includes(text)));
    this.shownFor = { lines, muted, filter, version, shown };
    return shown;
  }

  /* The lines shown, as a text file: no clipboard on a page served over plain HTTP */
  private save(): void {
    const text = this.shown.map((l) => `${l.when} ${l.level ? `[${l.level.toUpperCase()}][${l.tag}]: ` : '-- '}${l.text}`).join('\n');
    const link = document.createElement('a');
    link.href = URL.createObjectURL(new Blob([`${text}\n`], { type: 'text/plain' }));
    link.download = `${document.title.replace(/\W+/g, '-').toLowerCase() || 'display'}-logs.txt`;
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 1000);
  }

  private scrolled(event: Event): void {
    const list = event.currentTarget as HTMLElement;
    this.follow = list.scrollHeight - list.scrollTop - list.clientHeight < 24;
  }

  render() {
    const shown = this.shown;
    return html`<div class="logs panel">
      <span class="title">Logs</span>
      <div class="bar">
        <div class="levels">${LEVELS.map(({ level, label }) => html`<button class=${`btn level ${level}${this.muted.has(level) ? '' : ' on'}`}
          title=${label} @click=${() => this.toggleLevel(level)}>${level.toUpperCase()}</button>`)}</div>
        <input class="search" type="search" placeholder="filter" .value=${this.filter}
          @input=${(e: Event) => (this.filter = (e.target as HTMLInputElement).value)}>
        <button class=${this.paused ? 'btn on' : 'btn'} title=${this.paused ? 'Resume' : 'Pause'} @click=${this.togglePause}>
          ${this.paused ? icons.play : icons.pause}${this.paused && this.held.length ? html`<span>${this.held.length}</span>` : nothing}</button>
        <button class="btn" title="Save the lines shown" @click=${this.save}>${icons.save}</button>
        <button class="btn" title="Clear" @click=${() => { this.lines = []; this.held = []; this.incoming = []; }}>${icons.trash}</button>
      </div>
      <div class="list" @scroll=${this.scrolled}>
        ${repeat(shown, (l) => l.id, (l) => l.level
          ? html`<div class=${`line ${l.level}`}><span class="when">${l.when}</span><span class="tag">${l.tag}</span><span class="text">${l.text}</span></div>`
          : html`<div class="line marker"><span class="when">${l.when}</span><span class="text">${l.text}</span></div>`)}
        ${shown.length === 0 ? html`<p class="empty">${this.connected ? 'waiting for the display\'s logs...' : 'connecting to the display\'s logs...'}</p>` : nothing}
      </div>
    </div>`;
  }

  static styles = [theme, css`
    :host { display: block; height: 100%; padding: 22px 16px 16px; }
    .logs { height: 100%; display: flex; flex-direction: column; padding: 18px 12px 12px; min-height: 0; }
    .bar { display: flex; flex-wrap: wrap; align-items: center; gap: 8px; margin-bottom: 10px; }
    .levels { display: flex; gap: 4px; }
    .level { min-width: 32px; padding: 4px 6px; opacity: 0.55; }
    .level.on { opacity: 1; background: var(--button); box-shadow: var(--bevel); }
    .level.e { color: var(--log-e); } .level.w { color: var(--log-w); } .level.i { color: var(--log-i); }
    .level.c { color: var(--log-c); } .level.d { color: var(--log-d); } .level.v { color: var(--log-v); }
    .search { flex: 1; min-width: 120px; background: var(--field); border: 3px solid var(--dark); padding: 5px 8px;
      font-weight: 400; color: var(--ink); }
    .btn svg { width: 16px; height: 16px; }
    .list { flex: 1; min-height: 0; overflow: auto; background: var(--field); border: 3px solid var(--dark);
      padding: 6px 8px; font-weight: 400; font-size: 12px; line-height: 1.45; }
    .line { display: grid; grid-template-columns: 66px minmax(90px, 240px) 1fr; gap: 10px; }
    .line .when { color: var(--dim); }
    .line .tag { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .line .text { white-space: pre-wrap; word-break: break-word; }
    .line.e { color: var(--log-e); font-weight: 700; } .line.w { color: var(--log-w); } .line.i { color: var(--log-i); }
    .line.c { color: var(--log-c); } .line.d { color: var(--log-d); } .line.v { color: var(--log-v); }
    .line.marker { grid-template-columns: 66px 1fr; color: var(--dim); font-style: italic; }
    .empty { color: var(--dim); margin: 6px 0; }
    @media (max-width: 860px) {
      :host { padding: 18px 8px 8px; }
      .line { grid-template-columns: 1fr; gap: 0; margin-bottom: 4px; }
      .line .when { display: none; }
      .line .tag { font-size: 10px; opacity: 0.8; }
    }
  `];
}

customElements.define('zs-logs', LogsView);
