/* ESPHome's own interface in a tab (decision 14 of PLAN-WEB): the script of its v3 page, served by the display at
   /zilloscope/esphome.js (taken from the installed ESPHome when the firmware is built), loaded the first time the tab
   opens; then <esp-app> stays in the tab, hidden with it rather than removed (removed, it drops its listeners). In
   the light DOM: <esp-app> styles itself for the document. It follows the page's theme (its `scheme`, which it sets as
   `color-scheme` on <html>, as the page does): the tab takes the browser's colours for it (Canvas, CanvasText), as
   ESPHome's own page does. Its own theme button is hidden: the page's is in the header; its log panel too: the logs
   have their tab (web_server's log: false would take their events away from it); its heartbeat as well. */
import { LitElement, css, html } from 'lit';

import { theme } from '../style';
import { currentTheme, onTheme } from '../theme';

/* Into <esp-app>'s shadow root: rules of ours, to check against each new version of ESPHome's page (#scheme: its
   theme button; #beat: its heartbeat; #col_logs: its log panel, the second column of .flex-grid-half, whose first column then takes the
   middle, 900 px at most) */
const HIDDEN = `#scheme, #beat, #col_logs { display: none !important; }
  .flex-grid-half { grid-template-columns: minmax(0, 900px) !important; justify-content: center; }`;

export class EsphomeTab extends LitElement {
  static properties = {
    active: { type: Boolean },
    error: { state: true },
    loaded: { state: true },
  };

  declare active: boolean;
  declare error: string;
  declare loaded: boolean;
  private loading = false;
  private stopTheme?: () => void;

  constructor() {
    super();
    this.active = false;
    this.error = '';
    this.loaded = false;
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
      const app = document.createElement('esp-app') as HTMLElement & { scheme: string; updateComplete: Promise<boolean> };
      const icon = document.querySelector<HTMLLinkElement>('link[rel~=icon]');
      const iconHref = icon?.getAttribute('href');
      const metas = new Set(document.querySelectorAll('meta[name=viewport]'));
      this.appendChild(app);
      // Its first render (firstUpdated) takes the system's theme, puts its own icon in the page's and adds a viewport
      // that forbids zooming: ours back after it
      await app.updateComplete;
      app.scheme = currentTheme();
      if (icon && iconHref) icon.setAttribute('href', iconHref);
      for (const meta of document.querySelectorAll('meta[name=viewport]')) if (!metas.has(meta)) meta.remove();
      this.stopTheme = onTheme((theme) => (app.scheme = theme));
      if (app.shadowRoot) {
        const sheet = new CSSStyleSheet();
        sheet.replaceSync(HIDDEN);
        app.shadowRoot.adoptedStyleSheets = [...app.shadowRoot.adoptedStyleSheets, sheet];
      }
      this.loaded = true;
      setTimeout(() => (document.title = title), 1000);  // <esp-app> sets the title: ours back
    } catch (e) {
      this.loading = false;
      this.error = `ESPHome's interface did not load (${e})`;
    }
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.stopTheme?.();
  }

  render() {
    if (this.error) return html`<p class="error">${this.error}</p>`;
    return html`${this.loaded ? '' : html`<p>loading ESPHome's interface...</p>`}<slot></slot>`;
  }

  static styles = [theme, css`
    :host { display: flow-root; background: Canvas; color: CanvasText; min-height: 100%; }  /* flow-root: the margins of <esp-app> stay inside */
    p { margin: 0; padding: 16px; color: var(--dim); font-weight: 400; }
    .error { color: var(--warn); }
  `];
}

customElements.define('zs-esphome', EsphomeTab);
