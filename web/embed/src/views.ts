/* The views the page has for the display's tabs (tabs.ts), by tab name: the core's home tab, paint, setup, files. A tab the
   page has no view for (an extension's) gets the generic one (elements/extension-tab.ts). A view is an element that
   takes the channel. */
import type { TemplateResult } from 'lit';
import { html } from 'lit';

import type { Channel } from './channel';
import './elements/extension-tab';
import './elements/home/home-view';
import './elements/module-tab';
import './elements/paint/paint-view';
import './elements/setup/setup-view';
import { pageTabs } from './tabs';

export interface View {
  render(channel: Channel, files: boolean, closeFiles: () => void, active: boolean): TemplateResult;
  /* its drawer of files, which `files` asks it to open */
  hasFiles?: boolean;
}

export interface DisplayTab extends View {
  name: string;
  label: string;
}

export const VIEWS: Record<string, View> = {
  home: { render: (channel) => html`<zs-home .channel=${channel}></zs-home>` },
  paint: {
    hasFiles: true,
    render: (channel, files, closeFiles) =>
      html`<zs-paint .channel=${channel} ?files-open=${files} @files-closed=${closeFiles}></zs-paint>`,
  },
  // The memory card's files (the sd capability): a module apart, that only the displays with the tab have
  files: {
    render: (channel, _files, _closeFiles, active) => html`<zs-module-tab .channel=${channel} src="/zilloscope/files.js" view="zs-files"
      ?active=${active}></zs-module-tab>`,
  },
  // When a compiled extension has a setup assistant (setup_feature.h): the extensions' setup assistants
  setup: { render: (channel) => html`<zs-setup .channel=${channel}></zs-setup>` },
};

/* The tabs of this display's page (tabs.ts), each with its view */
export function displayTabs(info: Channel['info'], volumes: readonly string[]): DisplayTab[] {
  return pageTabs(info, volumes).map((tab) => {
    const view: View = VIEWS[tab.name] ?? {
      render: () => html`<zs-extension-tab .label=${tab.label} .description=${tab.description}
        .extension=${tab.name}></zs-extension-tab>`,
    };
    return { name: tab.name, label: tab.label, ...view };
  });
}
