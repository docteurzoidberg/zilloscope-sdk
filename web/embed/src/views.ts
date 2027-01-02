/* The views the page has for the display's tabs (tabs.ts), by tab name: the core's home tab and setup. Another's is a
   module of its component, when it has one (elements/module-tab.ts); else the generic one (elements/extension-tab.ts). A view is an element that
   takes the channel. */
import type { TemplateResult } from 'lit';
import { html } from 'lit';

import type { Channel } from './channel';
import './elements/extension-tab';
import './elements/home/home-view';
import './elements/module-tab';
import './elements/setup/setup-view';
import { pageTabs } from './tabs';

export interface View {
  /* active: its tab is the open one; drawer: its drawer is asked open (module-tab.ts) */
  render(channel: Channel, active: boolean, drawer: boolean): TemplateResult;
}

export interface DisplayTab extends View {
  name: string;
  label: string;
}

export const VIEWS: Record<string, View> = {
  home: { render: (channel) => html`<zs-home .channel=${channel}></zs-home>` },
  // When a compiled extension has a setup assistant (setup_feature.h): the extensions' setup assistants
  setup: { render: (channel) => html`<zs-setup .channel=${channel}></zs-setup>` },
};

/* The tabs of this display's page (tabs.ts), each with its view */
export function displayTabs(info: Channel['info'], volumes: readonly string[]): DisplayTab[] {
  return pageTabs(info, volumes).map((tab) => {
    const view: View = VIEWS[tab.name] ?? (tab.view ? {
      render: (channel, active, drawer) => html`<zs-module-tab .channel=${channel} src=${`/zilloscope/tabs/${tab.name}.js`}
        view=${tab.view!} ?active=${active} ?drawer-open=${drawer}></zs-module-tab>`,
    } : {
      render: () => html`<zs-extension-tab .label=${tab.label} .description=${tab.description}
        .extension=${tab.name}></zs-extension-tab>`,
    });
    return { name: tab.name, label: tab.label, ...view };
  });
}
