/* The features the page knows, by the name the display gives in /zilloscope/info (components/zilloscope_web,
   FEATURES): the page shows a tab for each feature the display has. A feature is an element that takes the channel. */
import type { TemplateResult } from 'lit';
import { html } from 'lit';

import type { Channel } from './channel';
import './elements/extension-tab';
import './elements/home/home-view';
import './elements/paint/paint-view';
import './elements/setup/setup-view';
import { pageTabs } from './tabs';

export interface Feature {
  name: string;
  label: string;
  /* The feature's element; `files` asks it to open its drawer of files, when it has one */
  render(channel: Channel, files: boolean, closeFiles: () => void): TemplateResult;
  hasFiles?: boolean;
}

/* The views the page has for the extensions' tabs, by extension name (none yet); the others get the generic one
   (elements/extension-tab.ts). */
export const EXTENSION_TABS: Record<string, Feature['render']> = {};

/* The tabs of this display's page (tabs.ts), each with its view */
export function displayTabs(info: Channel['info']): Feature[] {
  return pageTabs(info, FEATURES).map((tab) => {
    if (!tab.extension) return FEATURES.find((f) => f.name === tab.name)!;
    const render: Feature['render'] = EXTENSION_TABS[tab.name] ?? (() => html`<zs-extension-tab .label=${tab.label}
      .description=${tab.description} .extension=${tab.name}></zs-extension-tab>`);
    return { name: tab.name, label: tab.label, render };
  });
}

export const FEATURES: Feature[] = [
  {
    // Every display has it (home_feature.h): the first tab
    name: 'home',
    label: 'Home',
    render: (channel) => html`<zs-home .channel=${channel}></zs-home>`,
  },
  {
    name: 'paint',
    label: 'Paint',
    hasFiles: true,
    render: (channel, files, closeFiles) =>
      html`<zs-paint .channel=${channel} ?files-open=${files} @files-closed=${closeFiles}></zs-paint>`,
  },
  {
    // When a compiled extension has a setup assistant (setup_feature.h): the extensions' setup assistants
    name: 'setup',
    label: 'Setup',
    render: (channel) => html`<zs-setup .channel=${channel}></zs-setup>`,
  },
];
