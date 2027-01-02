/* A tab whose view is a module of its own, which only the displays that have the tab carry: run when it is first opened.
   The view is an element given the channel, told `active` (its tab is the open one). One that has a drawer names it
   (`drawer`): the top bar then has a button of that name, which sets `drawerOpen`; the view closes it by the event
   drawer-closed. */
import { LitElement, css, html } from 'lit';

import type { Channel } from '../channel';
import { emit } from '../events';
import { theme } from '../style';

type View = HTMLElement & { channel: Channel; active: boolean; readonly drawer?: string; drawerOpen?: boolean };

/* The module is in the page a display serves, as text (components/zilloscope_web, whole_page); a page served from its
   sources has it as a file */
async function run(tab: string): Promise<void> {
  const text = document.getElementById(`zs-tab-${tab}`)?.textContent;
  const url = text ? URL.createObjectURL(new Blob([text], { type: 'text/javascript' })) : `/zilloscope/tabs/${tab}.js`;
  await import(/* @vite-ignore */ url);
}

export class ModuleTab extends LitElement {
  static properties = {
    channel: { attribute: false },
    active: { type: Boolean },
    drawerOpen: { type: Boolean, attribute: 'drawer-open' },
    tab: {},
    view: {},  // the element the module defines; given the channel, and told `active`
    problem: { state: true },
  };

  declare channel: Channel;
  declare active: boolean;
  declare drawerOpen: boolean;
  declare tab: string;
  declare view: string;
  declare problem: string;
  private element?: View;
  private loading = false;

  updated(): void {
    if (this.element) this.tell(this.element);
    else if (this.active && !this.loading && !this.problem) void this.load();
  }

  private tell(element: View): void {
    element.active = this.active;
    if (element.drawer) element.drawerOpen = this.drawerOpen;
  }

  private async load(): Promise<void> {
    this.loading = true;
    try {
      await run(this.tab);
      const element = document.createElement(this.view) as View;
      element.channel = this.channel;
      this.tell(element);
      this.element = element;
      if (element.drawer) emit(this, 'drawer', element.drawer);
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

  static styles = [theme, css`
    :host { display: block; height: 100%; }  /* a view may fill the tab (paint's) */
    p { margin: 0; padding: 24px 16px; color: var(--dim); font-weight: 400; }
  `];
}

customElements.define('zs-module-tab', ModuleTab);
