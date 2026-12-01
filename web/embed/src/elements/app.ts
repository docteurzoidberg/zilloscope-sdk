/* The page's shell: the top bar (the display's name and size, a tab per feature the display has, ESPHome's interface
   when the display serves it, the state of the channel) and the open tab below. */
import { LitElement, css, html, nothing } from 'lit';

import type { Channel } from '../channel';
import { FEATURES } from '../features';
import { theme } from '../style';
import './esphome-tab';

const STATES = { connecting: 'connecting', live: 'live', http: 'live (http)', offline: 'offline' } as const;

export class ZilloscopeApp extends LitElement {
  static properties = {
    channel: { attribute: false },
    tab: { state: true },
    files: { state: true },
  };

  declare channel: Channel;
  declare tab: string;
  declare files: boolean;
  private stopListening?: () => void;

  constructor() {
    super();
    this.files = false;
  }

  connectedCallback(): void {
    super.connectedCallback();
    this.tab ??= this.features[0]?.name ?? (this.channel.info.esphome_ui ? 'esphome' : '');
    this.stopListening = this.channel.onState(() => this.requestUpdate());
    // ESPHome's interface stays in the document's DOM, outside the shadow roots: a child of this element, slotted
    if (this.channel.info.esphome_ui && !this.querySelector('zs-esphome')) {
      const tab = document.createElement('zs-esphome');
      tab.slot = 'esphome';
      this.appendChild(tab);
    }
  }

  updated(): void {
    const tab = this.querySelector('zs-esphome') as (HTMLElement & { active: boolean }) | null;
    if (tab) tab.active = this.tab === 'esphome';
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.stopListening?.();
  }

  private get features() {
    return FEATURES.filter((f) => this.channel.info.features.includes(f.name));
  }

  render() {
    const { info, state, ping } = this.channel;
    const feature = this.features.find((f) => f.name === this.tab);
    return html`<header>
      <h1>${info.name}<small>${info.width} × ${info.height}</small></h1>
      <nav>
        ${this.features.map((f) => html`<button class="btn ${this.tab === f.name ? 'on' : ''}" @click=${() => (this.tab = f.name)}>${f.label}</button>`)}
        ${info.esphome_ui ? html`<button class="btn ${this.tab === 'esphome' ? 'on' : ''}" @click=${() => (this.tab = 'esphome')}>ESPHome</button>` : nothing}
      </nav>
      <span class="grow"></span>
      <span class="state ${state}" title=${ping !== null ? `round trip ${ping.toFixed(0)} ms` : ''}>${STATES[state]}</span>
      ${feature?.hasFiles ? html`<button class="btn ${this.files ? 'on' : ''}" @click=${() => (this.files = !this.files)}>Images</button>` : nothing}
    </header>
    <main>
      ${this.features.map((f) => html`<section ?hidden=${this.tab !== f.name}>${f.render(this.channel, this.files && this.tab === f.name, () => (this.files = false))}</section>`)}
      ${info.esphome_ui ? html`<section ?hidden=${this.tab !== 'esphome'}><slot name="esphome"></slot></section>` : nothing}
      ${this.features.length === 0 && !info.esphome_ui ? html`<p class="none">This display offers nothing in its page yet
        (the <code>features</code> of its <code>zilloscope_web</code> block).</p>` : nothing}
    </main>`;
  }

  static styles = [theme, css`
    :host { display: flex; flex-direction: column; height: 100%; }
    header { flex: none; display: flex; align-items: center; gap: 12px; height: 56px; padding: 0 16px;
      background: var(--dark); border-bottom: 4px solid var(--ink); text-transform: uppercase; }
    h1 { margin: 0; font-size: 18px; color: var(--accent); text-shadow: 3px 3px 0 #000; letter-spacing: 0.12em;
      white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
    h1 small { color: var(--dim); font-size: 12px; text-shadow: none; margin-left: 8px; letter-spacing: 0.04em; }
    nav { display: flex; gap: 6px; }
    .grow { flex: 1; }
    .state { font-size: 11px; display: flex; align-items: center; gap: 6px; color: var(--dim); white-space: nowrap; }
    .state::before { content: ''; width: 8px; height: 8px; background: var(--dim); }
    .state.live, .state.http { color: var(--ok); }
    .state.live::before, .state.http::before { background: var(--ok); }
    .state.offline { color: var(--warn); }
    .state.offline::before { background: var(--warn); }
    main { flex: 1; min-height: 0; position: relative; }
    section { height: 100%; overflow: auto; }
    .none { padding: 24px; color: var(--dim); font-weight: 400; }
    @media (max-width: 860px) {
      header { gap: 8px; padding: 0 10px; }
      h1 small, .state { display: none; }
    }
  `];
}

customElements.define('zs-app', ZilloscopeApp);
