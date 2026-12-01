/* ESPHome's own interface in a tab (decision 14 of PLAN-WEB): the script of its v3 page, served by the display at
   /zilloscope/esphome.js (taken from the installed ESPHome when the firmware is built), loaded the first time the tab
   opens; then <esp-app> stays in the tab, hidden with it rather than removed (removed, it drops its listeners). In
   the light DOM: <esp-app> styles itself for the document. */
import { LitElement, css, html } from 'lit';

import { theme } from '../style';

export class EsphomeTab extends LitElement {
  static properties = {
    active: { type: Boolean },
    error: { state: true },
  };

  declare active: boolean;
  declare error: string;
  private loading = false;

  constructor() {
    super();
    this.active = false;
    this.error = '';
  }

  updated(): void {
    if (this.active && !this.loading) this.load();
  }

  private async load(): Promise<void> {
    this.loading = true;
    try {
      const title = document.title;
      const script = '/zilloscope/esphome.js';  // served by the display, not part of the build
      await import(/* @vite-ignore */ script);
      this.appendChild(document.createElement('esp-app'));
      setTimeout(() => (document.title = title), 1000);  // <esp-app> sets the title: ours back
    } catch (e) {
      this.loading = false;
      this.error = `ESPHome's interface did not load (${e})`;
    }
  }

  render() {
    return html`${this.error ? html`<p class="error">${this.error}</p>` : html`<p class="wait" ?hidden=${this.loading && this.childElementCount > 0}>loading ESPHome's interface...</p>`}<slot></slot>`;
  }

  static styles = [theme, css`
    :host { display: block; background: #fff; color: #000; min-height: 100%; }
    p { margin: 0; padding: 16px; color: var(--dim); font-weight: 400; }
    .error { color: var(--warn); }
  `];
}

customElements.define('zs-esphome', EsphomeTab);
