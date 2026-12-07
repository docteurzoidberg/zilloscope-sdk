/* The page's shell: the top bar (the display's name and size, a tab per feature and per extension's tab the display
   has, its logs and ESPHome's interface when the display serves it, a heart that beats at each answer of the display,
   the theme) and the open tab below. */
import { LitElement, css, html, nothing, svg } from 'lit';

import { SILENCE_MS, type Channel } from '../channel';
import { displayTabs } from '../features';
import { icons } from '../icons';
import { theme } from '../style';
import { currentTheme, onTheme, setTheme, type Theme } from '../theme';
import './esphome-tab';
import './logs-view';

/* The page's Z of 8 x 8 pixels, as its icon in page.html (there on a dark square) */
const LOGO = svg`<svg viewBox="0 0 8 8" fill="currentColor" aria-hidden="true"><path d="M1 1h6v1H1zM5 2h1v1H5zM4 3h1v1H4zM3 4h1v1H3zM2 5h1v1H2zM1 6h6v1H1z"/></svg>`;

/* A heart of 7 x 6 pixels */
const HEART = svg`<svg viewBox="0 0 7 6" fill="currentColor" aria-hidden="true"><path d="M1 0h2v1h1V0h2v1h1v2H6v1H5v1H4v1H3V5H2V4H1V3H0V1h1z"/></svg>`;
const BEAT: Keyframe[] = [
  { transform: 'scale(1)' }, { transform: 'scale(1.3)', offset: 0.15 }, { transform: 'scale(1)', offset: 0.3 },
  { transform: 'scale(1.15)', offset: 0.45 }, { transform: 'scale(1)', offset: 0.7 }, { transform: 'scale(1)' },
];

export class ZilloscopeApp extends LitElement {
  static properties = {
    channel: { attribute: false },
    tab: { state: true },
    files: { state: true },
    theme: { state: true },
  };

  declare channel: Channel;
  declare tab: string;
  declare files: boolean;
  declare theme: Theme;
  private stopListening?: () => void;
  private stopTheme?: () => void;
  private beats = 0;

  constructor() {
    super();
    this.files = false;
    this.theme = currentTheme();
  }

  connectedCallback(): void {
    super.connectedCallback();
    // A tab named by the address (#setup: the simulator's page leads there), else the first one
    const asked = location.hash.slice(1);
    if (!this.tab && this.features.some((f) => f.name === asked)) this.tab = asked;
    this.tab ??= this.features[0]?.name ?? (this.channel.info.esphome_ui ? 'logs' : '');
    this.stopListening = this.channel.onState(() => this.requestUpdate());
    this.stopTheme = onTheme((theme) => (this.theme = theme));
    // ESPHome's interface stays in the document's DOM, outside the shadow roots: a child of this element, slotted
    if (this.channel.info.esphome_ui && !this.querySelector('zs-esphome')) {
      const tab = document.createElement('zs-esphome') as HTMLElement & { home: string[] };
      tab.slot = 'esphome';
      tab.home = this.channel.info.home_entities ?? [];
      this.appendChild(tab);
    }
  }

  updated(): void {
    const tab = this.querySelector('zs-esphome') as (HTMLElement & { active: boolean }) | null;
    if (tab) tab.active = this.tab === 'esphome';
    // The heart beats once per answer to a ping
    if (this.channel.pongs !== this.beats) {
      this.beats = this.channel.pongs;
      this.renderRoot.querySelector('.heart svg')?.animate(BEAT, { duration: 600, easing: 'ease-out' });
    }
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.stopListening?.();
    this.stopTheme?.();
  }

  /* The display's features, then its extensions' tabs (tabs.ts) */
  private get features() {
    return displayTabs(this.channel.info);
  }

  render() {
    const { info, state, ping } = this.channel;
    const feature = this.features.find((f) => f.name === this.tab);
    return html`<header>
      <h1><span class="logo">${LOGO}</span>${info.name}<small>${info.width} × ${info.height}</small></h1>
      <nav>
        ${this.features.map((f) => html`<button class="btn ${this.tab === f.name ? 'on' : ''}" @click=${() => (this.tab = f.name)}>${f.label}</button>`)}
        ${info.esphome_ui ? html`<button class="btn ${this.tab === 'logs' ? 'on' : ''}" @click=${() => (this.tab = 'logs')}>Logs</button>
          <button class="btn ${this.tab === 'esphome' ? 'on' : ''}" @click=${() => (this.tab = 'esphome')}>ESPHome</button>` : nothing}
      </nav>
      <span class="grow"></span>
      ${feature?.hasFiles ? html`<button class="btn ${this.files ? 'on' : ''}" @click=${() => (this.files = !this.files)}>Images</button>` : nothing}
      ${this.renderHeart(state, ping)}
      <button class="btn theme" title=${this.theme === 'dark' ? 'Light theme' : 'Dark theme'} aria-label="Theme"
        @click=${() => setTheme(this.theme === 'dark' ? 'light' : 'dark')}>${this.theme === 'dark' ? icons.sun : icons.moon}</button>
    </header>
    ${this.channel.problem ? html`<p class="problem" role="alert">${this.channel.problem}</p>` : nothing}
    <main @open-tab=${(e: CustomEvent<string>) => (this.tab = e.detail)}>
      ${this.features.map((f) => html`<section ?hidden=${this.tab !== f.name}>${f.render(this.channel, this.files && this.tab === f.name, () => (this.files = false))}</section>`)}
      ${info.esphome_ui ? html`<section ?hidden=${this.tab !== 'logs'}><zs-logs ?active=${this.tab === 'logs'}></zs-logs></section>
        <section ?hidden=${this.tab !== 'esphome'}><slot name="esphome"></slot></section>` : nothing}
      ${this.features.length === 0 && !info.esphome_ui ? html`<p class="none">This display offers nothing in its page yet
        (the <code>features</code> of its <code>zilloscope_web</code> block).</p>` : nothing}
    </main>`;
  }

  /* Green on the WebSocket, orange on the HTTP fallback, red and still when the display does not answer */
  private renderHeart(state: Channel['state'], ping: number | null) {
    const ms = ping !== null ? `${ping.toFixed(0)} ms` : '';
    const label = { connecting: '...', live: ms, http: `http ${ms}`, offline: 'offline' }[state];
    const silent = this.channel.silent ? `no answer for ${SILENCE_MS / 1000} s: ` : '';
    const title = silent + { connecting: 'connecting', live: `live, round trip ${ms}`,
      http: `live over HTTP, round trip ${ms}`, offline: 'the display does not answer' }[state];
    return html`<span class=${`link ${state}`} title=${title}><span class="ms">${label}</span><span class="heart">${HEART}</span></span>`;
  }

  static styles = [theme, css`
    :host { display: flex; flex-direction: column; height: 100%; }
    /* Dark in both themes: its own colours */
    header { --ink: #f4f1e8; --dim: #9aa0b8; --accent: #f8b800; --dark: #0b0c12; --button: #3a3f56; --button-hover: #4a5070;
      --ok: #3ddc84; --http: #f8a000; --warn: #f85858; --bevel: inset -3px -3px 0 #23263a, inset 3px 3px 0 #50567a;
      flex: none; display: flex; align-items: center; gap: 12px; height: 56px; padding: 0 16px; color: var(--ink);
      background: var(--dark); border-bottom: 4px solid var(--ink); text-transform: uppercase; }
    h1 { margin: 0; font-size: 18px; color: var(--accent); text-shadow: 3px 3px 0 #000; letter-spacing: 0.12em;
      white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
    h1 { display: flex; align-items: center; gap: 10px; }
    .logo svg { display: block; width: 28px; height: 28px; filter: drop-shadow(3px 3px 0 #000); }
    h1 small { color: var(--dim); font-size: 12px; text-shadow: none; margin-left: 8px; letter-spacing: 0.04em; }
    nav { display: flex; gap: 6px; }
    .grow { flex: 1; }
    .link { display: flex; align-items: center; gap: 8px; color: var(--dim); white-space: nowrap; cursor: default; }
    .ms { font-size: 10px; min-width: 46px; text-align: right; }
    .heart { display: grid; place-items: center; width: 30px; height: 26px; }
    .heart svg { width: 28px; height: 24px; }
    .live .heart { color: var(--ok); }
    .http .heart { color: var(--http); }
    .offline .heart { color: var(--warn); opacity: 0.6; }
    .theme { padding: 4px 6px; }
    .theme svg { width: 20px; height: 20px; }
    .problem { flex: none; margin: 0; padding: 8px 16px; color: #0b0c12; background: #f85858; font-size: 13px; }
    main { flex: 1; min-height: 0; position: relative; }
    section { height: 100%; overflow: auto; }
    .none { padding: 24px; color: var(--dim); font-weight: 400; }
    @media (max-width: 860px) {
      header { gap: 8px; padding: 0 10px; }
      h1 small, .ms { display: none; }
    }
  `];
}

customElements.define('zs-app', ZilloscopeApp);
