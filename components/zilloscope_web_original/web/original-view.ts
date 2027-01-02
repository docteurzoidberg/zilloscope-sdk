/* ESPHome's own interface, the view of its tab: the script of its v3 page, served by the display at an address of its own (taken
   from the installed ESPHome when the firmware is built), loaded when the tab is first opened; then <esp-app> stays there,
   hidden with the tab rather than removed (removed, it drops its listeners). It follows the page's theme (its `scheme`, which
   it sets as `color-scheme` on <html>, as the page does): the tab takes the browser's colours for it (Canvas, CanvasText),
   as ESPHome's own page does. Its own theme button is hidden: the page's is in the header; its log panel too: the logs have
   their tab (web_server's log: false would take their events away from it); its heartbeat as well. */
import { LitElement, css, currentTheme, html, onTheme, theme } from 'zilloscope/page';

const SCRIPT = new URL('/zilloscope/tabs/original/esphome.js', location.href).href;

/* Into <esp-app>'s shadow root: rules of ours, to check against each new version of ESPHome's page (#scheme: its
   theme button; #beat: its heartbeat; #col_logs: its log panel, the second column of .flex-grid-half, whose first column
   then takes the middle, 900 px at most) */
const HIDDEN = `#scheme, #beat, #col_logs { display: none !important; }
  .flex-grid-half { grid-template-columns: minmax(0, 900px) !important; justify-content: center; }`;

type App = HTMLElement & { scheme: string; updateComplete: Promise<boolean> };

export class OriginalView extends LitElement {
  static properties = {
    active: { type: Boolean },
    app: { state: true },
    error: { state: true },
  };

  declare active: boolean;
  declare app: App | undefined;
  declare error: string;
  private loading = false;
  private stopTheme?: () => void;

  constructor() {
    super();
    this.active = false;
    this.error = '';
  }

  connectedCallback(): void {
    super.connectedCallback();
    this.stopTheme = onTheme((theme) => { if (this.app) this.app.scheme = theme; });
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.stopTheme?.();
  }

  updated(): void {
    if (this.active && !this.loading) void this.load();
  }

  private async load(): Promise<void> {
    this.loading = true;
    const title = document.title;
    const icon = document.querySelector<HTMLLinkElement>('link[rel~=icon]');
    const iconHref = icon?.getAttribute('href');
    const metas = new Set(document.querySelectorAll('meta[name=viewport]'));
    try {
      await import(/* @vite-ignore */ SCRIPT);
    } catch (e) {
      // The browser keeps a failed module for the page's life: only a reload asks for it again
      this.error = `ESPHome's interface did not load (${e}). Reload the page to try again.`;
      return;
    }
    const app = document.createElement('esp-app') as App;
    this.app = app;
    await this.updateComplete;
    // Its first render (firstUpdated) takes the system's theme, puts its own icon in the page's and adds a viewport
    // that forbids zooming: ours back after it
    await app.updateComplete;
    app.scheme = currentTheme();
    if (icon && iconHref) icon.setAttribute('href', iconHref);
    for (const meta of document.querySelectorAll('meta[name=viewport]')) if (!metas.has(meta)) meta.remove();
    if (app.shadowRoot) {
      const sheet = new CSSStyleSheet();
      sheet.replaceSync(HIDDEN);
      app.shadowRoot.adoptedStyleSheets = [...app.shadowRoot.adoptedStyleSheets, sheet];
    }
    setTimeout(() => (document.title = title), 1000);  // <esp-app> sets the title: ours back
  }

  render() {
    return this.app ?? (this.error ? html`<p class="error">${this.error}</p>` : html`<p>loading ESPHome's interface...</p>`);
  }

  static styles = [theme, css`
    :host { display: flow-root; min-height: 100%; background: Canvas; color: CanvasText; }  /* flow-root: the margins of <esp-app> stay inside */
    p { margin: 0; padding: 16px; font-weight: 400; }
    .error { color: var(--warn); }
  `];
}

customElements.define('zs-original', OriginalView);
