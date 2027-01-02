/* The view of the test extension's tab, the example of a component that brings its own: this file, built as ../test.js by
   `npm run embed` in web/ (`npm run embed -- <the component's folder>` for one of another repository), declared by
   registry.Tab(module="test.js", view="zs-test"). It sends a text to the extension's route and shows what comes back. */
import { LitElement, css, html, theme, type Channel } from 'zilloscope/page';

export class TestView extends LitElement {
  static properties = {
    active: { type: Boolean },  // whether its tab is the open one
    answer: { state: true },
  };

  declare channel: Channel;  // the page's, with the display
  declare active: boolean;
  declare answer: string;

  constructor() {
    super();
    this.answer = '';
  }

  private async send(): Promise<void> {
    const text = this.renderRoot.querySelector('input')!.value;
    try {
      const answer = await fetch('/zilloscope/test_echo', {
        method: 'POST', body: new TextEncoder().encode(text), headers: { 'content-type': 'application/octet-stream' },
      });
      this.answer = `${answer.status}: ${await answer.text()}`;
    } catch {
      this.answer = 'The display does not answer.';
    }
  }

  static styles = [theme, css`
    :host { display: block; padding: 24px 16px; }
    .panel { max-width: 640px; margin: 0 auto; padding: 22px 16px 16px; }
    .line { display: flex; gap: 8px; }
    input { flex: 1; min-width: 0; }
    output { display: block; margin-top: 12px; }
  `];

  render() {
    return html`<div class="panel"><span class="title">Test</span>
      <div class="line"><input aria-label="Text to send" value="hello"><button @click=${this.send}>Echo</button></div>
      <output>${this.answer}</output>
    </div>`;
  }
}

customElements.define('zs-test', TestView);
