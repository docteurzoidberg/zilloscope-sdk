/* Home Assistant card showing any zilloscope display as it is: the card runs the device's own logic (WebAssembly,
   common/mirror.ts) on the display state the device publishes (display_state / display_notification text sensors),
   so no frame travels and the animation stays smooth. One card for every display: the display state names the
   project, and the card loads that project's mirror module (/local/zilloscope/<project>.js) on demand.
   Installed as a dashboard resource (/local/zilloscope/zilloscope-card.js, type module).

   type: custom:zilloscope-card
   device: Zillominee                # the Home Assistant device (its name or id): its *_display_state sensor
   entity: sensor.x_display_state    # or the sensor itself (instead of device)
   notification_entity: …            # default: derived from entity (…_display_notification)
   led: { preset: diffuser }         # LED look (common/display.ts): a preset and/or parameters; default: the project's
   frame: true                       # the enclosure around the LEDs; frame_color: '#5a6236'
   delay: 500                        # minimum ms shown in the past; raised by itself to the device's lag
   controls: false                   # buttons for the device's services (tests); services: <ESPHome name> if several
   relay: ws://<relay>:8771/ws       # stream mode (E1.31): frames no mirror can compute; paint mode: the drawing,
                                     # which the relay fetches from the device while the card is on screen
   simulator: http://<pc>:8773       # a simulated device's page: its test bench in the card (folded), and the
                                     # definitions tried there (from any page or card) applied to this mirror too;
                                     # several addresses (a list) are tried together, the first to answer is kept
                                     # (the PC's browser may not reach WSL by the PC's own address: add localhost)
   module_url: /local/zilloscope/{project}.js   # where the mirror modules are, for a test

   The modes' Home Assistant values (weather…) are the ones of the device's YAML: the module names them. Device
   unavailable: the offline screen, in pixels like the device, since when. */
import { LedDisplay, type LedSettings } from '../common/display.js';
import { buildLab, type LabNode } from '../common/lab.js';
import { displayFields, Field } from '../common/display-state.js';
import { Mirror, type DisplayHeader, type InputSource } from '../common/mirror.js';
import { NO_CLOCK_SHIFT, type Catalog, type ClockShift, type LabDefinition, type PageMessage,
  type ServerMessage } from '../simulator/shared/messages.js';

interface HassEntity {
  state: string;
  attributes: Record<string, unknown>;
  last_changed?: string;
}
interface Hass {
  states: Record<string, HassEntity | undefined>;
  services: Record<string, Record<string, unknown>>;
  devices?: Record<string, { id: string; name?: string | null; name_by_user?: string | null }>;
  entities?: Record<string, { entity_id: string; device_id?: string | null }>;
  callService(domain: string, service: string, data?: Record<string, unknown>): Promise<unknown>;
}
interface CardConfig {
  device?: string;
  entity?: string;
  notification_entity?: string;
  led?: LedSettings;
  frame?: boolean;
  frame_color?: string;
  delay?: number;
  controls?: boolean;
  services?: string;
  relay?: string;
  simulator?: string | string[];
  module_url?: string;
}

const MONTHS = ['JAN', 'FEB', 'MAR', 'APR', 'MAY', 'JUN', 'JUL', 'AUG', 'SEP', 'OCT', 'NOV', 'DEC'];
const NOTIFICATION_TYPES: [string, string][] = [['0', 'info'], ['1', 'warning'], ['2', 'alert'], ['4', 'text only']];
const CACHE = 'zilloscope-card:';  // last display header per entity, to show an offline display at once

/* Last line of the offline screen: when the sensor became unavailable, as the device writes dates */
function offlineSince(entity: HassEntity | undefined): string {
  const at = entity?.last_changed ? new Date(entity.last_changed) : undefined;
  if (!at || Number.isNaN(at.getTime())) return '';
  const time = `${String(at.getHours()).padStart(2, '0')}:${String(at.getMinutes()).padStart(2, '0')}`;
  return at.toDateString() === new Date().toDateString() ? `SINCE ${time}`
    : `SINCE ${at.getDate()} ${MONTHS[at.getMonth()]} ${time}`;
}

const slug = (text: string) => text.toLowerCase().normalize('NFD').replace(/[̀-ͯ]/g, '')
  .replace(/[^a-z0-9]+/g, '_').replace(/^_|_$/g, '');

const STYLE = `
  :host { display: block; }
  ha-card { overflow: hidden; }
  .frame { padding: 4.5%; border-radius: 12px; background: var(--zs-frame, #5a6236);
    background-image: linear-gradient(160deg, rgba(255,255,255,0.14), rgba(0,0,0,0) 55%, rgba(0,0,0,0.18));
    box-shadow: inset 0 2px 0 rgba(255,255,255,0.18), inset 0 -3px 0 rgba(0,0,0,0.35); }
  .frame.bare { padding: 0; background: none; box-shadow: none; }
  .bezel { position: relative; background: #050505; border-radius: 8px; padding: 1.2%;
    box-shadow: inset 0 0 0 2px #2b2e20; }
  .blind { position: absolute; inset: 0; display: flex; flex-direction: column; align-items: center;
    justify-content: center; gap: 4px; color: #a9b27a; letter-spacing: 0.2em; text-transform: uppercase;
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace; font-size: 14px; }
  .blind small { letter-spacing: 0.05em; text-transform: none; font-size: 11px; color: #8d936e; }
  .blind[hidden] { display: none; }
  .frame.bare .bezel { border-radius: 0; padding: 0; box-shadow: none; }
  canvas { display: block; width: 100%; height: auto; border-radius: 3px; }
  canvas.empty { aspect-ratio: 3 / 1; }
  .message { padding: 10px 16px; color: var(--secondary-text-color); font-size: 13px; }
  .message[hidden] { display: none; }
  .controls { padding: 10px 12px 12px; display: grid; gap: 8px;
    font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace; font-size: 12px; }
  .controls[hidden] { display: none; }
  .label { color: #a9b27a; letter-spacing: 0.15em; text-transform: uppercase; font-size: 10px; margin-bottom: 4px; }
  .row { display: flex; flex-wrap: wrap; gap: 5px; align-items: center; }
  button, select, input { font: inherit; color: #d8dcc0; background: #2a2e1d; border: 1px solid #454b30;
    border-radius: 6px; padding: 4px 8px; }
  button { cursor: pointer; }
  button:hover { border-color: #7b8550; }
  button.on { background: #5a6236; border-color: #a9b27a; color: #f2f4e4; }
  input[type=text] { flex: 1; min-width: 120px; }
  input[type=number] { width: 56px; }
  label { display: inline-flex; gap: 4px; align-items: center; color: #b9bd9f; }
  .status { color: #8d936e; font-size: 11px; }
  .bench { padding: 0 12px 12px; font-family: ui-monospace, 'Cascadia Mono', Consolas, monospace; font-size: 12px; }
  .bench[hidden] { display: none; }
  .bench summary { cursor: pointer; color: #a9b27a; letter-spacing: 0.15em; text-transform: uppercase; font-size: 10px; }
  .lab { display: grid; gap: 6px; margin-top: 8px; }
  .lab-how, .muted { color: #8d936e; font-size: 11px; }
`;

class ZilloscopeCard extends HTMLElement {
  private config?: CardConfig;
  private hassState?: Hass;
  private root?: ShadowRoot;
  private entityId?: string;
  private notificationId?: string;
  private header?: DisplayHeader;
  private loading?: string;  // URL of the module being loaded
  /* The last module that did not load: tried again when the display names another, or after `wait` ms (doubling) */
  private failed?: { url: string; at: number; wait: number };
  /* A module older than the device's fingerprint under its address (the browser's copy from before the new one was
     copied): read again at most once a minute */
  private refreshedAt = 0;
  private mirror?: Mirror;
  private display?: LedDisplay;
  private sources: InputSource[] = [];
  private frameRequest = 0;
  private readonly seen = new Map<string, string>();
  private mode = '';
  private modeType = '';  // its type ("paint", "effects"...), from the mirror: the YAML may name it otherwise
  private effect = '';
  private displayState = '';
  private offline = false;
  private problem = '';
  private relayActive = false;
  private relaySocket?: WebSocket;
  private relayFrame?: Uint8Array;
  private relayAt = 0;
  private relayRetry = 0;
  private relayFailures = 0;  // connections refused in a row (no such display at the relay, add-on stopped)
  private relaySize = '';     // the relay's display, when it is not the card's: its frames are not drawn
  private relayHello?: { name?: string; width?: number; height?: number };  // checked again once the mirror is there
  /* Paint mode through the relay: the card asks for the drawing while it shows that mode on screen */
  private visible = true;
  private observer?: IntersectionObserver;
  private watchSent = false;
  private paintLive = false;
  private paintFrame?: Uint8Array;
  private paintDrawn = false;
  private paintBrightness = -1;
  /* Test bench of a simulated device (option simulator): its page's WebSocket, the definitions it applied */
  private simSocket?: WebSocket;
  private simTries: WebSocket[] = [];  // the addresses tried together, until one opens
  private simRetry = 0;
  private lab: LabDefinition[] = [];
  private labApplied = 0;  // definitions applied to the current mirror instance
  private clock: ClockShift = NO_CLOCK_SHIFT;  // the time it shows, shifted
  private bench?: LabNode;

  setConfig(config: CardConfig): void {
    if (!config?.device && !config?.entity) throw new Error('device (or entity, its display_state sensor) is required');
    this.config = { delay: 500, frame: true, controls: false, module_url: '/local/zilloscope/{project}.js', ...config };
    this.reset();
    this.build();
    this.sync();
  }

  /* Everything learnt from the last configuration: another entity, relay or simulator starts from nothing */
  private reset(): void {
    this.entityId = undefined;
    this.notificationId = undefined;
    this.header = undefined;
    this.loading = undefined;
    this.failed = undefined;
    this.refreshedAt = 0;
    this.mirror = undefined;
    this.display = undefined;
    this.sources = [];
    this.mode = this.modeType = this.effect = this.displayState = '';
    this.offline = false;
    this.problem = '';
    this.relayActive = false;
    this.relayFrame = undefined;
    this.relayFailures = 0;
    this.relaySize = '';
    this.relayHello = undefined;
    this.paintLive = false;
    this.paintFrame = undefined;
    this.paintDrawn = false;
    this.lab = [];
    this.labApplied = 0;
    this.clock = NO_CLOCK_SHIFT;
    this.bench = undefined;
    this.seen.clear();
  }

  set hass(hass: Hass) {
    this.hassState = hass;
    this.sync();
  }

  getCardSize(): number {
    return this.config?.controls ? 7 : 3;
  }

  static getStubConfig(hass: Hass): Partial<CardConfig> {
    const entity = Object.keys(hass.states).find((id) => id.startsWith('sensor.') && id.endsWith('_display_state') &&
      Mirror.header(hass.states[id]?.state) !== undefined);
    const deviceId = entity ? hass.entities?.[entity]?.device_id : undefined;
    const device = deviceId ? hass.devices?.[deviceId] : undefined;
    return device ? { device: device.name_by_user || device.name || deviceId! } : { entity: entity ?? '' };
  }

  connectedCallback(): void {
    if (!this.frameRequest) this.frameRequest = requestAnimationFrame(this.frame);
    this.observer ??= new IntersectionObserver((entries) => {
      this.visible = entries.some((e) => e.isIntersecting);
      this.updateWatch();
    });
    this.observer.observe(this);
    document.addEventListener('visibilitychange', this.updateWatch);
    this.connectRelay();
    this.connectSimulator();
  }

  disconnectedCallback(): void {
    cancelAnimationFrame(this.frameRequest);
    this.frameRequest = 0;
    this.observer?.disconnect();
    document.removeEventListener('visibilitychange', this.updateWatch);
    clearTimeout(this.relayRetry);
    this.relaySocket?.close();
    this.relaySocket = undefined;
    this.watchSent = false;
    this.paintLive = false;
    this.closeSimulator();
  }

  private closeSimulator(): void {
    clearTimeout(this.simRetry);
    for (const socket of this.simTries) socket.close();
    this.simTries = [];
    this.simSocket?.close();
    this.simSocket = undefined;
  }

  private build(): void {
    const config = this.config!;
    const root = this.root = this.shadowRoot ?? this.attachShadow({ mode: 'open' });
    root.innerHTML = `<style>${STYLE}</style><ha-card><div class="frame${config.frame ? '' : ' bare'}">` +
      `<div class="bezel"><canvas class="empty"></canvas><div class="blind" hidden>paint` +
      `<small>drawn from the display's web page</small></div></div></div><div class="message" hidden></div>` +
      `<div class="controls" hidden></div><details class="bench" hidden><summary>Test bench</summary>` +
      `<div class="lab"></div></details></ha-card>`;
    if (config.frame_color) (root.querySelector('.frame') as HTMLElement).style.setProperty('--zs-frame', config.frame_color);
    clearTimeout(this.relayRetry);
    this.relaySocket?.close();
    this.relaySocket = undefined;
    this.connectRelay();
    this.closeSimulator();
    this.connectSimulator();
  }

  private setMessage(text: string, retry?: () => void): void {
    if (text === this.problem) return;
    this.problem = text;
    const message = this.root?.querySelector('.message') as HTMLElement | null;
    if (!message) return;
    message.hidden = !text;
    message.textContent = text;
    if (retry) {
      const button = document.createElement('button');
      button.textContent = 'retry';
      button.style.marginLeft = '8px';
      button.onclick = retry;
      message.append(button);
    }
  }

  /* ---- which entities: the device's display_state sensor */

  private resolveEntities(hass: Hass): string | undefined {
    const config = this.config!;
    if (config.entity) return config.entity;
    const wanted = config.device!;
    const devices = Object.values(hass.devices ?? {});
    const byId = devices.find((d) => d.id === wanted);
    // Other devices may share the display's name (the add-on's media players are named after it): the one with a
    // display_state sensor is the display.
    const candidates = byId ? [byId] :
      devices.filter((d) => [d.name_by_user, d.name].some((n) => n && (n === wanted || slug(n) === slug(wanted))));
    const ids = new Set(candidates.map((d) => d.id));
    return Object.values(hass.entities ?? {}).find((e) => !!e.device_id && ids.has(e.device_id) &&
      e.entity_id.startsWith('sensor.') && e.entity_id.endsWith('_display_state'))?.entity_id;
  }

  /* ---- mirror */

  /* Loads the project's module named by the display state (or the last one seen for this entity). One that failed is
     tried again when the display names another, or after 30 s, 60 s, 120 s… (each try of a refused one is a new
     WebAssembly instance; hass changes many times a second) */
  private loadMirror(header: DisplayHeader, again = false): void {
    const url = `${this.config!.module_url!.replace('{project}', header.project)}?v=${header.fingerprint}`;
    if (this.loading === url && !again) return;
    const failed = this.failed;
    if (failed?.url === url && !again && performance.now() - failed.at < failed.wait) return;
    this.loading = url;
    // The browser imports a module once per address; each card runs its own instance (its own delay and inputs). A
    // module read again gets another address (`again`): the first one keeps the copy it had.
    const address = again ? `${url}&r=${Date.now()}` : url;
    Mirror.load(address, this.config!.delay).then((mirror) => {
        if (this.loading !== url) return;
        this.failed = undefined;
        this.mirror = mirror;
        this.sources = mirror.inputs();
        const canvas = this.root!.querySelector('canvas')!;
        canvas.classList.remove('empty');
        this.display = new LedDisplay(canvas, mirror.width, mirror.height, { ...mirror.led, ...this.config!.led });
        this.seen.clear();
        for (const d of this.lab) mirror.lab(d.kind, d.name, d.type, d.params);
        this.labApplied = this.lab.length;
        mirror.setClock(this.clock);
        if (this.config!.controls) this.buildControls(mirror);
        if (this.relayHello) this.checkRelaySize(this.relayHello);
        this.sync();
    }).catch((error: Error) => {
      if (this.loading !== url) return;
      this.loading = undefined;
      const wait = this.failed?.url === url ? Math.min(this.failed.wait * 2, 300_000) : 30_000;
      this.failed = { url, at: performance.now(), wait };
      this.setMessage(`${header.project}: mirror module not loaded (${url}): ${error.message}; ` +
        `tried again in ${wait / 1000} s`, () => {
        this.failed = undefined;
        this.loadMirror(header, true);
      });
    });
  }

  /* The module's fingerprint is not the device's although its address names the device's: the browser kept the
     file of before (its cache keeps /local files a month). Read again from Home Assistant, at most once a minute. */
  private refreshMirror(header: DisplayHeader): void {
    if (performance.now() - this.refreshedAt < 60_000 && this.refreshedAt) return;
    this.refreshedAt = performance.now();
    const url = `${this.config!.module_url!.replace('{project}', header.project)}?v=${header.fingerprint}`;
    fetch(url, { cache: 'reload' }).catch(() => undefined).finally(() => this.loadMirror(header, true));
  }

  /* Feeds the mirror with what changed in Home Assistant */
  private sync(): void {
    const hass = this.hassState, config = this.config;
    if (!hass || !config || !this.root) return;
    this.entityId ??= this.resolveEntities(hass);
    if (!this.entityId) {
      this.setMessage(`${config.device}: no such device with a display_state sensor`);
      return;
    }
    this.notificationId ??= config.notification_entity ?? this.entityId.replace(/display_state$/, 'display_notification');
    const entity = hass.states[this.entityId];
    const state = entity?.state;
    const header = Mirror.header(state);
    if (header) {
      if (this.changed('header', JSON.stringify(header))) localStorage.setItem(CACHE + this.entityId, JSON.stringify(header));
      this.header = header;
    } else if (!this.header) {
      const cached = localStorage.getItem(CACHE + this.entityId);
      if (cached) this.header = JSON.parse(cached) as DisplayHeader;
    }
    if (!this.header) {
      this.setMessage(entity === undefined ? `${this.entityId}: not found`
        : state?.startsWith('1;') ? `${this.entityId}: an older firmware (display state 1;), without the project's name`
        : `${this.entityId}: waiting for the device's display state`);
      return;
    }
    this.loadMirror(this.header);
    const mirror = this.mirror;
    if (!mirror) return;
    if (header && header.fingerprint !== mirror.fingerprint) {
      this.setMessage(`${header.project}: the card's module (${mirror.fingerprint}) was built from another configuration or ` +
        `code than the device (${header.fingerprint}): copy the new module to Home Assistant (the card reads it again ` +
        `every minute)`);
      this.refreshMirror(header);
    } else if (this.relaySize) {
      this.setMessage(this.relaySize);
    } else {
      this.setMessage(entity === undefined ? `${this.entityId}: not found` : '');
    }
    // Device unavailable (or not yet known): the offline screen.
    this.offline = !header;
    this.updateWatch();
    mirror.setOffline(this.offline, this.offline ? offlineSince(entity) : '');
    const text = hass.states[this.notificationId]?.state ?? '';
    if (header && this.changed('state', state + '\n' + text)) {
      mirror.setState(state!, text);
      const fields = displayFields(state) ?? [];
      this.displayState = fields[Field.STATE] ?? '';
      this.mode = fields[Field.MODE] ?? '';
      this.modeType = mirror.modeType(this.mode);
      this.effect = fields[Field.EFFECT] ?? '';
      this.highlight();
      this.updateWatch();
    }
    // The Home Assistant values the device's modes subscribe to.
    for (const source of this.sources) {
      const input = hass.states[source.entity];
      if (!input) continue;
      const value = source.attribute ? String(input.attributes[source.attribute] ?? '') : input.state;
      if (this.changed(`input:${source.key}`, value)) mirror.input(source.key, value);
    }
  }

  private changed(key: string, value: string): boolean {
    if (this.seen.get(key) === value) return false;
    this.seen.set(key, value);
    return true;
  }

  private readonly frame = (): void => {
    this.frameRequest = requestAnimationFrame(this.frame);
    const mirror = this.mirror;
    if (!mirror || !this.display) return;
    const pixels = mirror.render();
    // Paint mode: the drawing is on the device only (its web page sends it there), not in the display state.
    const blind = this.root?.querySelector('.blind') as HTMLElement | null;
    const known = mirror.frameKnown;
    // The drawing itself when the relay has it (the mirror knows the frame again over a notification)
    const painted = !known && !this.offline && this.modeType === 'paint' && this.paintLive && !!this.paintFrame;
    if (blind && blind.hidden !== (known || painted)) blind.hidden = known || painted;
    if (painted) {
      if (!this.paintDrawn || this.paintBrightness !== mirror.brightness) {
        this.display.setBrightness(mirror.brightness);
        this.display.draw(this.paintFrame!);
        this.paintDrawn = true;
        this.paintBrightness = mirror.brightness;
      }
      return;
    }
    this.paintDrawn = false;
    // Stream mode with a relay: its frames (live) instead of the mirror's placeholder. A notification shown over
    // the stream is the mirror's (the relay only sees the stream).
    if (!this.offline && this.mode === 'stream' && this.displayState === 'main' && this.relayActive &&
        performance.now() - this.relayAt < 2000) {
      if (this.relayFrame) {
        this.display.setBrightness(mirror.brightness);
        this.display.draw(this.relayFrame);  // shown as sent, as the device does
        this.relayFrame = undefined;
      }
      return;
    }
    if (!pixels) return;
    this.display.setBrightness(mirror.brightness);
    this.display.draw(pixels);
  };

  /* ---- stream frames from the relay: binary messages only */

  private connectRelay(): void {
    const url = this.config?.relay;
    if (!url || this.relaySocket || !this.isConnected) return;
    const socket = this.relaySocket = new WebSocket(url);
    socket.binaryType = 'arraybuffer';
    socket.onopen = () => {
      this.relayFailures = 0;
      this.watchSent = false;
      this.updateWatch();
      this.sync();
    };
    socket.onmessage = (event) => {
      if (!(event.data instanceof ArrayBuffer)) {
        try {
          const message = JSON.parse(event.data as string) as { t?: string; active?: boolean; live?: boolean;
            name?: string; width?: number; height?: number };
          if (message.t === 'relay') {
            this.relayActive = !!message.active;
            this.checkRelaySize(message);
          }
          if (message.t === 'paint') {
            this.paintLive = !!message.live;
            if (!this.paintLive) this.paintFrame = undefined;
          }
        } catch {
          // not a relay message
        }
        return;
      }
      // A frame of another size: another display's (a relay of several, /ws without a name), not drawn
      const size = this.mirror ? this.mirror.width * this.mirror.height * 3 : event.data.byteLength;
      if (event.data.byteLength !== size) return;
      if (this.watchSent && this.paintLive) {
        // The paint mode's drawing, from the device
        this.paintFrame = new Uint8Array(event.data);
        this.paintDrawn = false;
        return;
      }
      this.relayFrame = new Uint8Array(event.data);
      this.relayAt = performance.now();
      this.relayActive = true;
    };
    let opened = false;
    socket.addEventListener('open', () => { opened = true; });
    socket.onclose = () => {
      if (this.relaySocket !== socket) return;
      this.relaySocket = undefined;
      this.watchSent = false;
      this.paintLive = false;
      this.paintFrame = undefined;
      // Refused twice in a row (the browser does not tell a 404 from a relay down): said, tried again all the same
      if (!opened && ++this.relayFailures === 2) {
        this.relaySize = `relay: ${url} does not answer: no such display at the relay (its name in lower case after ` +
          `/ws/), or the add-on is not running`;
        this.sync();
      }
      this.relayRetry = window.setTimeout(() => this.connectRelay(), 3000);
    };
  }

  /* The relay's display must be the card's: the same size (else its frames would be drawn shifted) */
  private checkRelaySize(hello: { name?: string; width?: number; height?: number }): void {
    this.relayHello = hello;
    const mirror = this.mirror;
    const wrong = !!mirror && hello.width !== undefined && (hello.width !== mirror.width || hello.height !== mirror.height);
    this.relaySize = wrong ? `relay: ${this.config?.relay} serves a display of ${hello.width} × ${hello.height}` +
      `${hello.name ? ` (${hello.name})` : ''}, not this ${mirror!.width} × ${mirror!.height} one: its frames are not shown`
      : '';
    this.sync();
  }

  /* The relay connects to the device (one of its few WebSocket places) only while a card shows its paint mode on
     screen: the card says when it starts and stops. */
  private readonly updateWatch = (): void => {
    const socket = this.relaySocket;
    const wanted = this.modeType === 'paint' && !this.offline && this.visible && !document.hidden && this.isConnected;
    if (!socket || socket.readyState !== WebSocket.OPEN || wanted === this.watchSent) return;
    socket.send(JSON.stringify({ t: 'watch', paint: wanted }));
    this.watchSent = wanted;
    if (!wanted) {
      this.paintLive = false;
      this.paintFrame = undefined;
    }
  };

  /* ---- test bench of a simulated device: its page's WebSocket (web/simulator/server), JSON messages only */

  private connectSimulator(): void {
    const option = this.config?.simulator;
    const bases = (Array.isArray(option) ? option : option ? [option] : []).map((b) => b.replace(/\/+$/, ''));
    if (!bases.length || this.simSocket || this.simTries.length || !this.isConnected) return;
    // Every address at once; the first that opens is kept, the others closed. A round left behind (the card
    // configured again, or taken off the page) is closed by closeSimulator; one that opens late is ignored.
    const tries = this.simTries = bases.map((b) => new WebSocket(`${b.replace(/^http/, 'ws')}/ws`));
    let settled = false, failed = 0;
    tries.forEach((socket, i) => {
      socket.onopen = () => {
        if (settled || this.simTries !== tries) { socket.close(); return; }
        settled = true;
        this.simTries = [];
        tries.forEach((other) => { if (other !== socket) other.close(); });
        this.useSimulator(socket, bases[i]);
      };
      socket.onerror = () => {
        if (this.simTries !== tries) return;
        if (!settled && ++failed === tries.length) {
          this.simTries = [];
          clearTimeout(this.simRetry);
          this.simRetry = window.setTimeout(() => this.connectSimulator(), 3000);
        }
      };
    });
  }

  private useSimulator(socket: WebSocket, base: string): void {
    if (!this.isConnected) { socket.close(); return; }
    this.simSocket = socket;
    socket.onerror = null;
    socket.binaryType = 'arraybuffer';
    socket.onmessage = (event) => {
      if (event.data instanceof ArrayBuffer) {
        // Stream mode: the simulated device's frames (a built-in source of its bench reaches no relay)
        this.relayFrame = new Uint8Array(event.data);
        this.relayAt = performance.now();
        this.relayActive = true;
        return;
      }
      if (typeof event.data !== 'string') return;
      const message = JSON.parse(event.data) as ServerMessage;
      if (message.t === 'describe') {
        const { project, catalog } = message.description;
        if (this.header && project !== this.header.project) {
          this.setMessage(`simulator: ${base} is the simulator of ${project}, not of ${this.header.project}`);
          return;
        }
        const before = this.labApplied;
        this.lab = message.lab;
        this.clock = message.clock ?? NO_CLOCK_SHIFT;  // a simulator older than the clock shift sends none
        this.mirror?.setClock(this.clock);
        if (catalog) this.buildBench(catalog);
        if (this.mirror && this.header) {
          if (before > 0) {
            // Back to the YAML (or the simulator restarted): a fresh mirror, then the definitions still applied.
            this.loading = undefined;
            this.loadMirror(this.header);
          } else {
            for (const d of this.lab) this.mirror.lab(d.kind, d.name, d.type, d.params);
            this.labApplied = this.lab.length;
          }
        }
      } else if (message.t === 'clock') {
        this.clock = message.clock;
        this.mirror?.setClock(this.clock);
        this.bench?.setClock(this.clock);
      } else if (message.t === 'lab') {
        const d = message.definition;
        this.lab = [...this.lab.filter((x) => x.kind !== d.kind || x.name !== d.name), d];
        if (this.mirror?.lab(d.kind, d.name, d.type, d.params)) this.labApplied++;
      }
    };
    socket.onclose = () => {
      if (this.simSocket !== socket) return;
      this.simSocket = undefined;
      this.simRetry = window.setTimeout(() => this.connectSimulator(), 3000);
    };
  }

  private simSend(message: PageMessage): void {
    if (this.simSocket?.readyState === WebSocket.OPEN) this.simSocket.send(JSON.stringify(message));
  }

  private buildBench(catalog: Catalog): void {
    const bench = this.root?.querySelector('.bench') as HTMLDetailsElement | null;
    if (!bench) return;
    bench.hidden = false;
    this.bench = buildLab(catalog, (m) => this.simSend(m), 'lab-form', null);
    this.bench.setClock(this.clock);
    bench.querySelector('.lab')!.replaceChildren(this.bench);
  }

  /* ---- controls: the device's services (tests; dashboards use standard cards) */

  /* ESPHome name of the device's services (esphome.<name>_mode): `services`, else the only one with a mode list */
  private servicePrefix(): string | undefined {
    if (this.config?.services) return this.config.services;
    const services = Object.keys(this.hassState?.services.esphome ?? {});
    const names = services.filter((s) => s.endsWith('_mode_next')).map((s) => s.slice(0, -'_mode_next'.length));
    return names.length === 1 ? names[0] : undefined;
  }

  private call(service: string, data: Record<string, unknown> = {}): void {
    const prefix = this.servicePrefix();
    if (!this.hassState || !prefix) {
      this.setStatus('several devices: set "services:" (the ESPHome name) in the card configuration');
      return;
    }
    this.setStatus(`esphome.${prefix}_${service}`);
    this.hassState.callService('esphome', `${prefix}_${service}`, data).catch((error: { message?: string }) => {
      this.setStatus(`esphome.${prefix}_${service}: ${error?.message ?? 'failed'}`);
    });
  }

  private setStatus(text: string): void {
    const status = this.root?.querySelector('.status');
    if (status) status.textContent = text;
  }

  private buildControls(mirror: Mirror): void {
    const box = this.root!.querySelector('.controls') as HTMLElement;
    box.hidden = false;
    box.replaceChildren();
    const el = <K extends keyof HTMLElementTagNameMap>(tag: K, props: Partial<HTMLElementTagNameMap[K]> = {},
      ...children: (Node | string)[]): HTMLElementTagNameMap[K] => {
      const node = Object.assign(document.createElement(tag), props);
      node.append(...children);
      return node;
    };
    const button = (text: string, onclick: () => void, data: Record<string, string> = {}) => {
      const b = el('button', { textContent: text, onclick });
      Object.assign(b.dataset, data);
      return b;
    };
    const section = (label: string, ...rows: HTMLElement[]) =>
      el('div', {}, el('div', { className: 'label', textContent: label }), ...rows);

    const modes = el('div', { className: 'row' },
      ...mirror.list('modes').map((m) => button(m, () => this.call('mode', { name: m }), { mode: m })),
      button('◄', () => this.call('mode_prev')), button('►', () => this.call('mode_next')),
      button('stream', () => this.call('start_stream'), { mode: 'stream' }), button('■', () => this.call('stop_stream')));
    const effects = el('div', { className: 'row' },
      ...mirror.list('effects').map((e) => button(e, () => this.call('start_effect', { name: e }), { effect: e })),
      button('◄', () => this.call('previous_effect')), button('►', () => this.call('next_effect')),
      button('stop', () => this.call('stop_effect')));
    const type = el('select', {}, ...NOTIFICATION_TYPES.map(([value, label]) => el('option', { value, textContent: label })));
    const content = el('input', { type: 'text', value: 'HELLO FROM HOME ASSISTANT' });
    const timeout = el('input', { type: 'number', value: '0', min: '0', title: 'timeout in s, 0 = one scroll pass' });
    const send = () => {
      const seconds = Number(timeout.value) || 0;
      if (!content.value.trim()) return;
      if (seconds > 0) this.call('notify_timed', { type: Number(type.value), content: content.value, timeout: seconds });
      else this.call('notify', { type: Number(type.value), content: content.value });
    };
    content.addEventListener('keydown', (e) => { if (e.key === 'Enter') send(); });
    const raw = el('input', { type: 'checkbox', onchange: () => { this.display!.raw = raw.checked; } });
    box.append(section('Modes', modes), section('Effects', effects),
      section('Notification', el('div', { className: 'row' }, type, content, timeout, button('send', send))),
      section('Card', el('div', { className: 'row' }, el('label', {}, raw, 'raw pixels'), el('span', { className: 'status' }))));
    this.highlight();
  }

  /* Current mode and effect, as the device publishes them */
  private highlight(): void {
    this.root?.querySelectorAll<HTMLButtonElement>('button[data-mode]').forEach((b) =>
      b.classList.toggle('on', b.dataset.mode === this.mode));
    this.root?.querySelectorAll<HTMLButtonElement>('button[data-effect]').forEach((b) =>
      b.classList.toggle('on', this.modeType === 'effects' && b.dataset.effect === this.effect));
  }
}

customElements.define('zilloscope-card', ZilloscopeCard);
(window as unknown as { customCards?: object[] }).customCards ??= [];
(window as unknown as { customCards: object[] }).customCards.push({
  type: 'zilloscope-card',
  name: 'Zilloscope display',
  description: 'A zilloscope LED display (Megazillo, Zillominee…), rendered in the browser from its published display state.',
  preview: false,
});
