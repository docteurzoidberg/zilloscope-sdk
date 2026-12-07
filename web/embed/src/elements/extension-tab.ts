/* An extension's tab the page has no element of its own for (tabs.ts): its label and what it is for. */
import { LitElement, css, html } from 'lit';

import { theme } from '../style';

export class ExtensionTab extends LitElement {
  static properties = {
    label: {},
    description: {},
    extension: {},
  };

  declare label: string;
  declare description: string;
  declare extension: string;

  static styles = [theme, css`
    :host { display: block; padding: 24px 16px; }
    .panel { max-width: 640px; padding: 22px 16px 16px; }
    p { margin: 0 0 8px; font-weight: 400; }
    .dim { color: var(--dim); }
  `];

  render() {
    return html`<div class="panel"><span class="title">${this.label}</span>
      ${this.description ? html`<p>${this.description}</p>` : ''}
      <p class="dim">The extension ${this.extension} brings this tab; this page has no view of its own for it yet.</p>
    </div>`;
  }
}

customElements.define('zs-extension-tab', ExtensionTab);
