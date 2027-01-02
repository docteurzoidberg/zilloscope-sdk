/* A tab whose view is a file of its own, which only the displays that have the tab carry: loaded when it is first opened. */
import { LitElement, css, html } from 'lit';

import type { Channel } from '../channel';
import { theme } from '../style';

export class ModuleTab extends LitElement {
  static properties = {
    channel: { attribute: false },
    active: { type: Boolean },
    src: {},
    view: {},  // the element the module defines; given the channel, and told `active`
    problem: { state: true },
  };

  declare channel: Channel;
  declare active: boolean;
  declare src: string;
  declare view: string;
  declare problem: string;
  private element?: HTMLElement & { channel: Channel; active: boolean };
  private loading = false;

  updated(): void {
    if (this.element) this.element.active = this.active;
    else if (this.active && !this.loading && !this.problem) void this.load();
  }

  private async load(): Promise<void> {
    this.loading = true;
    try {
      await import(/* @vite-ignore */ this.src);
      this.element = Object.assign(document.createElement(this.view), { channel: this.channel, active: this.active });
    } catch {
      // The browser keeps a failed module for the page's life: only a reload asks for it again
      this.problem = 'This tab could not be loaded from the display. Reload the page to try again.';
    }
    this.loading = false;
    this.requestUpdate();
  }

  render() {
    return this.element ?? html`<p>${this.problem || 'loading...'}</p>`;
  }

  static styles = [theme, css`p { margin: 0; padding: 24px 16px; color: var(--dim); font-weight: 400; }`];
}

customElements.define('zs-module-tab', ModuleTab);
