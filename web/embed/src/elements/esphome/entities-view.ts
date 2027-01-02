/* The ESPHome tab: the display's entities drawn by the page from ESPHome's web API (esphome/entities.ts), in the
   page's look (mockup esphome-entities of PLAN-WEB: the list, with the console's diagnostics). Nothing is known in
   advance: whatever entities the device's YAML declares come from /events and are drawn by their domain; a domain
   not drawn here shows its state, and a way to ESPHome's own interface in a display that has its tab
   (components/zilloscope_web_original). The firmware tells only which entities the
   home tab already drives (/zilloscope/info home_entities): tagged "home", left out unless "all" is chosen. The
   stream is open only while the tab is shown (each one takes a connection of the display). */
import { LitElement, css, html, nothing } from 'lit';

import { emit } from '../../events';
import {
  CATEGORIES, Entities, READ_ONLY, clock, colorQuery, commandUrl, detailUrl, device as readDevice, duration, hexColor,
  signalBars, type Device, type Entity,
} from '../../esphome/entities';
import { icons, type IconName } from '../../icons';
import { theme } from '../../style';

/* The name of the tab of ESPHome's own interface, when the display has it */
export const ORIGINAL = 'original';

const ALL_KEY = 'zilloscope-esphome-all';  // "all": the entities the home tab drives shown too
const OPEN_KEY = 'zilloscope-esphome-closed';  // the groups folded, kept in the browser
const DIAGNOSTIC = CATEGORIES[2];
const STALE_MS = 15000;  // no event for that long: the display is shown offline
const LONG_TEXT = 28;  // a longer value takes the diagnostics' whole width

/* An entity's icon: from its mdi icon or its name when they say what it is, else from its domain */
const BY_WORD: [RegExp, IconName][] = [
  [/wifi|signal|rssi/, 'wifi'], [/timer|clock|uptime/, 'clock'], [/restart|reboot|reload/, 'restart'],
  [/monitor|display|carousel/, 'mode'], [/message|notif/, 'message'], [/auto-fix|effect|magic/, 'effects'],
  [/bright|bulb|light/, 'bulb'], [/power|relay|psu/, 'power'], [/eye/, 'eye'], [/status|connect/, 'check'],
];
const BY_DOMAIN: Record<string, IconName> = {
  switch: 'toggle', light: 'bulb', button: 'press', number: 'sliders', select: 'list', text: 'text', sensor: 'gauge',
  binary_sensor: 'check', text_sensor: 'text', fan: 'fan', lock: 'lock', cover: 'blinds', valve: 'blinds',
  date: 'clock', time: 'clock', datetime: 'clock',
};
function iconOf(entity: Entity): IconName {
  const words = `${entity.icon} ${entity.name}`.toLowerCase();
  return BY_WORD.find(([re]) => re.test(words))?.[1] ?? BY_DOMAIN[entity.domain] ?? 'chip';
}

const num = (v: unknown) => (typeof v === 'number' ? v : Number(v));

export class EntitiesView extends LitElement {
  static properties = {
    active: { type: Boolean },
    home: { attribute: false },
    original: { type: Boolean },
    all: { state: true },
    closed: { state: true },
    message: { state: true },
    upload: { state: true },
  };

  declare active: boolean;
  declare home: string[];
  declare original: boolean;  // the display has ESPHome's own interface, in a tab
  declare all: boolean;
  declare closed: Set<string>;
  declare message: string;
  declare upload: string;
  private entities = new Entities();
  private device?: Device;
  private lastEvent = 0;
  private source?: EventSource;
  private timer = 0;
  private asked = new Set<string>();

  constructor() {
    super();
    this.active = false;
    this.home = [];
    this.all = localStorage.getItem(ALL_KEY) === '1';
    this.message = '';
    this.upload = '';
    let closed: string[] = [];
    try {
      closed = JSON.parse(localStorage.getItem(OPEN_KEY) ?? '[]') as string[];
    } catch { /* none */ }
    this.closed = new Set(closed);
  }

  updated(changed: Map<string, unknown>): void {
    if (changed.has('active')) this.active ? this.open() : this.close();
    this.drawHistories();
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.close();
  }

  private open(): void {
    if (this.source) return;
    const source = new EventSource('/events');
    this.source = source;
    source.addEventListener('ping', (e) => {
      this.device = readDevice(JSON.parse((e as MessageEvent).data || '{}'), this.device);
      this.seen();
    });
    source.addEventListener('state', (e) => {
      const data = JSON.parse((e as MessageEvent).data) as Record<string, unknown>;
      const result = this.entities.state(data);
      if (result === 'unknown') void this.askDetails(String(data.name_id ?? data.id));
      this.seen();
    });
    source.addEventListener('sorting_group', (e) => {
      if (this.entities.sortingGroup(JSON.parse((e as MessageEvent).data))) this.requestUpdate();
    });
    // The counters (uptime) and the link's state move every second
    this.timer = window.setInterval(() => this.requestUpdate(), 1000);
  }

  private close(): void {
    this.source?.close();
    this.source = undefined;
    clearInterval(this.timer);
  }

  private seen(): void {
    this.lastEvent = Date.now();
    this.requestUpdate();
  }

  /* An entity whose first event was missed: its details, once */
  private async askDetails(id: string): Promise<void> {
    if (this.asked.has(id)) return;
    this.asked.add(id);
    try {
      const response = await fetch(detailUrl(id));
      if (response.ok && this.entities.state(await response.json()) === 'changed') this.requestUpdate();
    } catch { /* the next events */ }
  }

  private async command(entity: Entity, action: string): Promise<void> {
    try {
      const response = await fetch(commandUrl(entity, action), {
        method: 'POST', headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      });
      this.message = response.ok ? '' : `${entity.name}: the display refused (${response.status})`;
    } catch (e) {
      this.message = `${entity.name}: ${(e as Error).message}`;
    }
  }

  private isHome(entity: Entity): boolean {
    return this.home.includes(entity.id);
  }

  private shown(entity: Entity): boolean {
    return this.all || (!this.isHome(entity) && entity.is_disabled_by_default !== true);
  }

  private setAll(all: boolean): void {
    this.all = all;
    localStorage.setItem(ALL_KEY, all ? '1' : '0');
  }

  private toggleGroup(name: string, event: Event): void {
    const closed = new Set(this.closed);
    if ((event.currentTarget as HTMLDetailsElement).open) closed.delete(name);
    else closed.add(name);
    this.closed = closed;
    localStorage.setItem(OPEN_KEY, JSON.stringify([...closed]));
  }

  render() {
    const online = Date.now() - this.lastEvent < STALE_MS;
    const shown = this.entities.sorted((e) => this.shown(e));
    const hidden = this.entities.byId.size - shown.length;
    // The diagnostics read only go to the screen; everything else to the lists of its group
    const screen = shown.filter((e) => this.entities.groupOf(e) === DIAGNOSTIC && READ_ONLY.has(e.domain));
    const groups = this.entities.groups.map((g) => ({
      name: g.name,
      entities: shown.filter((e) => this.entities.groupOf(e) === g.name && !screen.includes(e)),
    })).filter((g) => g.entities.length);
    const uptime = this.device ? this.device.uptime + (Date.now() - this.device.at) / 1000 : 0;

    return html`<div class="page">
      <section class="panel device"><span class="title">Device</span>
        <span class="name">${this.device?.title || '...'}</span>
        <span class="fact"><span class="led ${online ? '' : 'off'}"></span><b>${online ? 'online' : this.lastEvent ? 'offline' : 'connecting'}</b></span>
        ${this.device ? html`<span class="fact">started <b>${duration(uptime)}</b> ago</span>` : nothing}
        <span class="grow"></span>
        <span class="filter">
          <button class="btn ${this.all ? '' : 'on'}" @click=${() => this.setAll(false)}
            title="Leave out what the home tab drives">not in home</button>
          <button class="btn ${this.all ? 'on' : ''}" @click=${() => this.setAll(true)}>all</button>
        </span>
      </section>

      ${this.entities.byId.size === 0 ? html`<p class="wait">${online ? 'no entity' : 'waiting for the display\'s entities...'}</p>` : nothing}

      ${groups.map((g) => html`<details class="panel group" ?open=${!this.closed.has(g.name)} @toggle=${(e: Event) => this.toggleGroup(g.name, e)}>
        <summary>${icons[g.name === CATEGORIES[1] ? 'restart' : g.name === DIAGNOSTIC ? 'chip' : 'sliders']}<span>${g.name}</span><span class="count">${g.entities.length}</span></summary>
        <div class="body">${g.entities.map((e) => this.row(e))}</div>
      </details>`)}

      ${screen.length ? this.renderScreen(screen) : nothing}

      ${hidden > 0 && !this.all ? html`<p class="note">${hidden} ${hidden > 1 ? 'entities' : 'entity'} left out: the home tab
        drives ${hidden > 1 ? 'them' : 'it'}. <button class="link" @click=${() => this.setAll(true)}>show all</button></p>` : nothing}

      ${this.device?.ota ? this.renderUpdate() : nothing}

      ${this.message ? html`<p class="message">${this.message}</p>` : nothing}
      ${this.original ? html`<p class="note">An entity this tab does not draw shows its state:
        <button class="link" @click=${() => emit(this, 'open-tab', ORIGINAL)}>ESPHome's own interface</button> has all of them.</p>` : nothing}
    </div>`;
  }

  /* ---- one row: icon, name, control */

  private row(entity: Entity) {
    return html`<div class="ent ${this.isHome(entity) ? 'home' : ''}">
      <span class="icon">${icons[iconOf(entity)]}</span>
      <span class="name">${entity.name}</span>
      <span class="ctl">${this.control(entity)}</span>
    </div>`;
  }

  private control(e: Entity) {
    switch (e.domain) {
      case 'switch':
        return e.assumed_state === true
          ? html`${this.press(e, 'off', 'turn_off')}${this.press(e, 'on', 'turn_on')}`
          : this.toggle(e);
      case 'light': return this.light(e);
      case 'fan': return html`${e.speed_count ? this.range(e, `turn_on`, 'speed_level', num(e.speed_level) || 0, 0, num(e.speed_count), 1) : nothing}${this.toggle(e)}`;
      case 'button': return this.press(e, 'press', 'press');
      case 'number':
        return html`${e.mode === 1
          ? html`<input class="field num" type="number" .value=${String(e.value ?? '')} min=${String(e.min_value ?? '')} max=${String(e.max_value ?? '')} step=${String(e.step ?? 1)}
              @change=${(ev: Event) => this.command(e, `set?value=${(ev.target as HTMLInputElement).value}`)}>`
          : this.range(e, 'set', 'value', num(e.value), num(e.min_value), num(e.max_value), num(e.step) || 1)}
          ${e.uom ? html`<span class="uom">${e.uom}</span>` : nothing}`;
      case 'select':
        return html`<select class="field" @change=${(ev: Event) => this.command(e, `set?option=${encodeURIComponent((ev.target as HTMLSelectElement).value)}`)}>
          ${((e.option as string[]) ?? []).map((o) => html`<option ?selected=${o === e.value}>${o}</option>`)}</select>`;
      case 'text':
        return html`<input class="field" type=${e.mode === 1 ? 'password' : 'text'} .value=${String(e.value ?? '')}
          maxlength=${String(e.max_length ?? 255)}
          @change=${(ev: Event) => this.command(e, `set?value=${encodeURIComponent((ev.target as HTMLInputElement).value)}`)}>`;
      case 'date': case 'time': case 'datetime':
        return html`<input class="field" type=${e.domain === 'datetime' ? 'datetime-local' : e.domain} .value=${String(e.value ?? '').replace(' ', 'T')}
          @change=${(ev: Event) => this.command(e, `set?value=${(ev.target as HTMLInputElement).value.replace('T', ' ')}`)}>`;
      case 'lock': return this.states(e, [['lock', 'lock', 'LOCKED'], ['unlock', 'unlock', 'UNLOCKED'], ['open', 'open', '']]);
      case 'cover': case 'valve': return this.states(e, [['open', 'open', 'OPEN'], ['stop', 'stop', ''], ['close', 'close', 'CLOSED']]);
      case 'binary_sensor': return html`<span class="value"><span class="led ${e.state === 'ON' ? '' : 'off dim'}"></span>${e.state}</span>`;
      case 'sensor': return this.reading(e);
      case 'text_sensor': return this.text(e);
      default: return html`<span class="value">${e.state || String(e.value ?? '')}</span>
        ${this.original ? html`<button class="btn small" title="Drawn by ESPHome's own interface" @click=${() => emit(this, 'open-tab', ORIGINAL)}>ESPHome</button>` : nothing}`;
    }
  }

  private toggle(e: Entity) {
    const on = e.state === 'ON' || e.value === true;
    return html`<button class="switch ${on ? 'on' : ''}" role="switch" aria-checked=${on} aria-label=${e.name}
      @click=${() => this.command(e, on ? 'turn_off' : 'turn_on')}></button>`;
  }

  private press(e: Entity, label: string, action: string) {
    return html`<button class="btn small" @click=${() => this.command(e, action)}>${label}</button>`;
  }

  private states(e: Entity, buttons: [string, string, string][]) {
    return html`${buttons.map(([label, action, state]) => html`<button class="btn small ${state && e.state === state ? 'on' : ''}"
      @click=${() => this.command(e, action)}>${label}</button>`)}`;
  }

  /* A slider sends its value when let go; the figure beside it follows while it moves */
  private range(e: Entity, action: string, key: string, value: number, min: number, max: number, step: number) {
    return html`<input type="range" min=${String(Number.isFinite(min) ? min : 0)} max=${String(Number.isFinite(max) ? max : 100)}
      step=${String(step)} .value=${String(Number.isFinite(value) ? value : 0)} aria-label=${`${e.name} ${key}`}
      @input=${(ev: Event) => { const out = (ev.target as HTMLElement).nextElementSibling; if (out) out.textContent = (ev.target as HTMLInputElement).value; }}
      @change=${(ev: Event) => this.command(e, `${action}?${key}=${(ev.target as HTMLInputElement).value}`)}>
      <span class="value fig">${Number.isFinite(value) ? value : ''}</span>`;
  }

  private light(e: Entity) {
    const effects = ((e.effects as string[]) ?? []).filter((x) => x !== 'None');
    return html`
      ${e.brightness !== undefined ? this.range(e, 'turn_on', 'brightness', num(e.brightness), 0, 255, 1) : nothing}
      ${e.color_temp !== undefined ? this.range(e, 'turn_on', 'color_temp', num(e.color_temp), num(e.min_mireds) || 153, num(e.max_mireds) || 500, 1) : nothing}
      ${e.color_mode === 'rgb' || e.color_mode === 'rgbw' || e.color_mode === 'rgbww'
        ? html`<input class="swatch" type="color" .value=${hexColor(e.color)} aria-label=${`${e.name} colour`}
            @change=${(ev: Event) => this.command(e, `turn_on?${colorQuery((ev.target as HTMLInputElement).value)}`)}>` : nothing}
      ${effects.length ? html`<select class="field fx" @change=${(ev: Event) => this.command(e, `turn_on?effect=${encodeURIComponent((ev.target as HTMLSelectElement).value)}`)}>
          ${['None', ...effects].map((x) => html`<option ?selected=${x === (e.effect ?? 'None')}>${x}</option>`)}</select>` : nothing}
      ${this.toggle(e)}`;
  }

  private reading(e: Entity) {
    const value = num(e.value);
    if (e.uom === 'dBm' && Number.isFinite(value)) return html`${this.bars(value)}<span class="value">${e.state}</span>`;
    if (e.uom === 's' && Number.isFinite(value)) return html`<span class="value">${duration(this.ticking(e))}</span>`;
    return html`<span class="value">${e.state || (Number.isFinite(value) ? value : '-')}</span>`;
  }

  private text(e: Entity) {
    const value = e.state || String(e.value ?? '');
    if (!value) return html`<span class="value dim">-</span>`;
    return value.length > LONG_TEXT
      ? html`<span class="long" title=${value}>${value}</span>${this.copy(value)}`
      : html`<span class="value">${value}</span>`;
  }

  private copy(value: string) {
    return html`<button class="btn small icon-btn" title="Copy" aria-label="Copy" @click=${() => void navigator.clipboard?.writeText(value)}>${icons.copy}</button>`;
  }

  private bars(dbm: number) {
    const n = signalBars(dbm);
    return html`<span class="bars" title=${`${n} of 4`}>${[6, 10, 14, 18].map((h, i) => html`<i class=${i < n ? '' : 'no'} style=${`height:${h}px`}></i>`)}</span>`;
  }

  /* A duration in seconds (uptime) goes on between its events */
  private ticking(e: Entity): number {
    const value = num(e.value);
    return /uptime/i.test(`${e.name} ${e.icon}`) || String(e.icon).includes('timer') ? value + (Date.now() - e.at) / 1000 : value;
  }

  /* ---- the diagnostics' screen */

  private renderScreen(entities: Entity[]) {
    return html`<section class="lcd"><span class="lcd-title">${DIAGNOSTIC}</span>
      <div class="cells">${entities.map((e) => this.cell(e))}</div>
    </section>`;
  }

  private cell(e: Entity) {
    const value = num(e.value);
    const text = e.state || String(e.value ?? '');
    let shown: unknown = text || '-';
    if (e.domain === 'binary_sensor') shown = html`<span class=${e.state === 'ON' ? 'ok' : 'off'}>● ${e.state === 'ON' ? 'on' : 'off'}</span>`;
    else if (e.domain === 'sensor' && e.uom === 's' && Number.isFinite(value)) shown = clock(this.ticking(e));
    else if (e.domain === 'sensor' && e.uom === 'dBm' && Number.isFinite(value)) shown = html`${this.bars(value)}${text}`;
    const long = typeof shown === 'string' && shown.length > LONG_TEXT;
    const history = e.domain === 'sensor' && e.uom !== 's' && e.history.length > 1;  // a duration only grows
    return html`<div class="cell ${long ? 'wide' : ''}">
      <div class="k">${e.name}${this.isHome(e) ? html`<span class="tag">home</span>` : nothing}</div>
      <div class="v ${long ? 'small' : ''}">${shown}${long ? this.copy(text) : nothing}</div>
      ${history ? html`<svg class="spark" data-id=${e.id} viewBox="0 0 120 24" preserveAspectRatio="none"></svg>` : nothing}
    </div>`;
  }

  /* The histories of the numeric diagnostics, drawn after each render */
  private drawHistories(): void {
    for (const el of this.renderRoot.querySelectorAll<SVGElement>('svg.spark')) {
      const values = this.entities.byId.get(el.dataset.id ?? '')?.history ?? [];
      const min = Math.min(...values), max = Math.max(...values), span = max - min || 1;
      const step = 120 / Math.max(values.length - 1, 1);
      el.innerHTML = values.map((v, i) => `<rect x="${(i * step).toFixed(1)}" y="${(20 - ((v - min) / span) * 18).toFixed(1)}" width="${Math.max(step, 1.5).toFixed(1)}" height="2"/>`).join('');
    }
  }

  /* ---- the firmware update (web_server's ota: true) */

  private renderUpdate() {
    return html`<details class="panel group" ?open=${!this.closed.has('update')} @toggle=${(e: Event) => this.toggleGroup('update', e)}>
      <summary>${icons.export}<span>Firmware update</span></summary>
      <div class="body">
        <div class="row"><input class="field" type="file" accept=".bin,application/octet-stream" id="firmware">
          <button class="btn on" @click=${this.sendFirmware}>Upload</button></div>
        ${this.upload ? html`<p class="note">${this.upload}</p>` : nothing}
      </div>
    </details>`;
  }

  private readonly sendFirmware = (): void => {
    const file = (this.renderRoot.querySelector('#firmware') as HTMLInputElement | null)?.files?.[0];
    if (!file) {
      this.upload = 'choose a firmware file (.bin) first';
      return;
    }
    const form = new FormData();
    form.append('update', file);
    const request = new XMLHttpRequest();
    request.upload.onprogress = (e) => (this.upload = `sending: ${Math.round((e.loaded / e.total) * 100)} %`);
    request.onload = () => (this.upload = request.status === 200 ? 'sent: the display restarts' : `the display refused (${request.status})`);
    request.onerror = () => (this.upload = 'the upload failed');
    request.open('POST', '/update');
    request.send(form);
    this.upload = 'sending: 0 %';
  };

  static styles = [theme, css`
    :host { display: block; }
    .page { max-width: 900px; margin: 0 auto; padding: 26px 16px 30px; display: grid; gap: 22px; }
    .wait { margin: 0; color: var(--dim); font-weight: 400; }
    .grow { flex: 1; }
    .dim { color: var(--dim); }

    .device { display: flex; flex-wrap: wrap; align-items: center; gap: 8px 18px; padding: 18px 14px 14px; }
    .device .name { font-size: 16px; color: var(--accent); text-transform: uppercase; }
    .fact { font-size: 11px; color: var(--dim); }
    .fact b { color: var(--ink); }
    .filter { display: flex; gap: 6px; }
    .filter .btn { font-size: 10px; padding: 3px 8px; }
    .led { display: inline-block; width: 10px; height: 10px; background: var(--ok, #3ddc84); box-shadow: 0 0 0 2px var(--dark); margin-right: 6px; }
    .led.off { background: var(--warn); }
    .led.off.dim { background: var(--dash, #50567a); }

    .group { padding: 0; }
    .group > summary { list-style: none; cursor: pointer; padding: 12px 14px; display: flex; align-items: center; gap: 10px; text-transform: uppercase; }
    .group > summary::-webkit-details-marker { display: none; }
    .group > summary::after { content: '+'; margin-left: auto; color: var(--accent); }
    .group[open] > summary::after { content: '-'; }
    .group > summary svg { width: 20px; height: 20px; color: var(--accent); }
    .count { color: var(--dim); font-size: 11px; }
    .body { padding: 0 14px 14px; }

    .ent { display: grid; grid-template-columns: 22px minmax(110px, 1fr) minmax(0, 1.5fr); align-items: center; gap: 12px;
      padding: 9px 0; border-top: 2px dashed var(--dash, #50567a); }
    .ent:first-child { border-top: 0; }
    .ent .icon { display: grid; color: var(--accent); }
    .ent .icon svg { width: 20px; height: 20px; }
    .ent .name { overflow-wrap: anywhere; }
    .ent.home .name::after { content: 'home'; margin-left: 8px; padding: 0 4px; font-size: 9px; color: var(--dim);
      border: 2px solid var(--dash, #50567a); vertical-align: middle; }
    .ctl { display: flex; align-items: center; justify-content: flex-end; gap: 10px; min-width: 0; }
    .value { text-align: right; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .fig { flex: none; min-width: 36px; }
    .uom { color: var(--dim); }
    .long { font-size: 11px; font-weight: 400; color: var(--dim); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; min-width: 0; }
    input[type=range] { flex: 1; min-width: 80px; accent-color: var(--on); }
    .field { min-width: 0; flex: 1; background: var(--field); border: 3px solid var(--dark); padding: 6px 8px; font-weight: 400; color: var(--ink); }
    .field.num { flex: 0 1 120px; }
    .field.fx { flex: 0 1 140px; }
    .swatch { width: 38px; height: 28px; padding: 0; border: 3px solid var(--dark); background: none; cursor: pointer; flex: none; }
    .small { font-size: 10px; padding: 3px 8px; }
    .icon-btn { padding: 2px 4px; }
    .icon-btn svg { width: 14px; height: 14px; }
    .switch { position: relative; width: 58px; height: 28px; border: 3px solid var(--dark); background: var(--field);
      cursor: pointer; padding: 0; flex: none; }
    .switch::after { content: ''; position: absolute; top: 2px; left: 2px; width: 20px; height: 18px;
      background: var(--button); box-shadow: var(--bevel); }
    .switch.on { background: var(--on); }
    .switch.on::after { left: 30px; }
    .bars { display: inline-flex; align-items: flex-end; gap: 2px; height: 16px; flex: none; }
    .bars i { width: 4px; background: var(--ok, #3ddc84); box-shadow: 0 0 0 1px var(--dark); }
    .bars i.no { background: var(--dash, #50567a); }
    @media (max-width: 560px) {
      .ent { grid-template-columns: 22px 1fr; }
      .ctl { grid-column: 1 / -1; justify-content: flex-start; }
    }

    /* the diagnostics: a screen, green on black in both themes */
    .lcd { position: relative; background: #0b0c12; border: 4px solid var(--ink); box-shadow: 6px 6px 0 var(--dark);
      padding: 16px 14px 14px; color: #3ddc84; }
    .lcd-title { position: absolute; top: -11px; left: 10px; padding: 0 6px; font-size: 11px; background: #0b0c12;
      color: #f8b800; text-transform: uppercase; }
    .cells { display: grid; grid-template-columns: repeat(auto-fill, minmax(190px, 1fr)); gap: 14px; }
    .cell { min-width: 0; }
    .cell.wide { grid-column: 1 / -1; }
    .k { color: #2a8f57; font-size: 10px; text-transform: uppercase; }
    .tag { margin-left: 6px; padding: 0 3px; border: 1px solid #1d5c3a; font-size: 9px; }
    .v { font-size: 18px; text-shadow: 0 0 6px #3ddc8466; overflow-wrap: anywhere; display: flex; align-items: center; gap: 8px; }
    .v.small { font-size: 11px; font-weight: 400; text-shadow: none; }
    .v .off { color: #f85858; }
    .v .btn { color: #3ddc84; background: #11161a; border-color: #1d5c3a; box-shadow: none; }
    .lcd .bars { height: 18px; }
    .lcd .bars i { width: 5px; background: #3ddc84; box-shadow: none; }
    .lcd .bars i.no { background: #1d5c3a; }
    .spark { display: block; width: 100%; height: 24px; margin-top: 4px; fill: #3ddc84; border-bottom: 1px solid #1d5c3a; }

    .row { display: flex; align-items: center; gap: 10px; }
    .note { margin: 0; font-size: 11px; font-weight: 400; color: var(--dim); }
    .message { margin: 0; color: var(--warn); font-weight: 400; }
    .link { background: none; border: 0; padding: 0; color: var(--accent); text-decoration: underline; cursor: pointer; font-weight: 700; }
  `];
}

customElements.define('zs-entities', EntitiesView);
