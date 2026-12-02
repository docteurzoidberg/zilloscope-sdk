/* The display, live, in the home tab: the display's own drawing code (its mirror module, served by a display built
   with zilloscope_web mirror: true, and by the simulator) fed with the state the home feature sends, as the Home
   Assistant card does with the device's display_state sensor (web/common/mirror.ts). In the paint mode the mirror
   cannot know the drawing: a link to the paint tab instead. Without a mirror: the mode and the effect in big. */
import { LitElement, css, html, nothing } from 'lit';

import { LedDisplay } from '../../../../common/display.js';
import { Mirror } from '../../../../common/mirror.js';
import { emit } from '../../events';
import type { HomeClient } from '../../home/client';
import { icons } from '../../icons';
import { theme } from '../../style';

const MIRROR_URL = '/zilloscope/mirror.js';

export class HomeScreen extends LitElement {
  static properties = {
    client: { attribute: false },
    failed: { state: true },
    blind: { state: true },
    loading: { state: true },
  };

  declare client: HomeClient;
  declare failed: string;
  declare blind: boolean;
  declare loading: boolean;
  private mirror?: Mirror;
  private display?: LedDisplay;
  private frame = 0;
  private stop?: () => void;
  private inputs = new Map<string, string>();

  constructor() {
    super();
    this.failed = '';
    this.blind = false;
    this.loading = false;
  }

  connectedCallback(): void {
    super.connectedCallback();
    this.stop = this.client.onChange(() => this.changed());
    this.changed();
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.stop?.();
    cancelAnimationFrame(this.frame);
    this.frame = 0;
  }

  private changed(): void {
    if (this.client.info?.mirror && !this.mirror && !this.loading && !this.failed) void this.load();
    this.feed();
    this.requestUpdate();
  }

  private async load(): Promise<void> {
    this.loading = true;
    try {
      const mirror = await Mirror.load(MIRROR_URL, 250);
      await this.updateComplete;
      const canvas = this.renderRoot.querySelector('canvas');
      if (!canvas) throw new Error('no canvas');
      this.display = new LedDisplay(canvas, mirror.width, mirror.height, mirror.led);
      this.mirror = mirror;
      this.feed();
      this.frame = requestAnimationFrame(this.draw);
    } catch (e) {
      this.failed = `the display's mirror did not load (${e})`;
    } finally {
      this.loading = false;
    }
  }

  /* The state and the Home Assistant values, to the mirror */
  private feed(): void {
    const state = this.client.state;
    if (!this.mirror || !state?.display) return;
    for (const [key, value] of Object.entries(state.inputs ?? {})) {
      if (this.inputs.get(key) === value) continue;
      this.inputs.set(key, value);
      this.mirror.input(key, value);
    }
    this.mirror.setState(state.display, state.text, this.client.receivedAt);
  }

  private readonly draw = (): void => {
    this.frame = requestAnimationFrame(this.draw);
    const mirror = this.mirror;
    if (!mirror || !this.display) return;
    const pixels = mirror.render();
    if (this.blind === mirror.frameKnown) this.blind = !mirror.frameKnown;
    if (!pixels) return;
    this.display.setBrightness(mirror.brightness);
    this.display.draw(pixels);
  };

  render() {
    const info = this.client.info, state = this.client.state;
    const live = Boolean(info?.mirror) && !this.failed;
    return html`<div class="screen ${live ? '' : 'text'}">
      ${live ? html`<canvas></canvas>` : html`<div class="big">
        <span class="label">mode</span><span class="value">${state?.mode ?? '...'}</span>
        ${state?.effect && state.effect !== 'none' && state.mode === 'effects' ? html`<span class="label">effect</span><span class="value">${state.effect}</span>` : nothing}
        ${state && !state.on ? html`<span class="off">display off</span>` : nothing}
      </div>`}
      ${live && this.blind ? html`<div class="blind">
        <p>Drawn from the page: only the paint tab shows it.</p>
        <button class="btn on" @click=${() => emit(this, 'open-tab', 'paint')}>${icons.pencil}Paint</button>
      </div>` : nothing}
      ${this.loading ? html`<p class="note">loading the display's mirror...</p>` : nothing}
      ${this.failed ? html`<p class="note">${this.failed}</p>` : nothing}
    </div>`;
  }

  static styles = [theme, css`
    :host { display: block; }
    .screen { position: relative; display: flex; justify-content: center; }
    canvas { display: block; width: 100%; height: auto; image-rendering: pixelated; background: #000;
      border: 4px solid #0b0c12; }
    .text { background: #0b0c12; border: 4px solid #0b0c12; min-height: 140px; align-items: center; }
    .big { display: grid; grid-template-columns: auto auto; gap: 6px 14px; align-items: baseline; padding: 20px;
      color: #f4f1e8; }
    .label { font-size: 11px; color: #9aa0b8; text-transform: uppercase; text-align: right; }
    .value { font-size: 22px; color: #f8b800; text-shadow: 3px 3px 0 #000; }
    .off { grid-column: 1 / -1; color: #f85858; text-align: center; text-transform: uppercase; }
    .blind { position: absolute; inset: 4px; display: flex; flex-direction: column; align-items: center;
      justify-content: center; gap: 12px; background: #0b0c12e0; color: #f4f1e8; text-align: center; padding: 12px; }
    .blind p { margin: 0; font-weight: 400; }
    .note { position: absolute; bottom: 8px; left: 0; right: 0; margin: 0; text-align: center; font-size: 11px;
      font-weight: 400; color: #9aa0b8; }
  `];
}

customElements.define('zs-home-screen', HomeScreen);
