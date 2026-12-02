/* The features the page knows, by the name the display gives in /zilloscope/info (components/zilloscope_web,
   FEATURES): the page shows a tab for each feature the display has. A feature is an element that takes the channel. */
import type { TemplateResult } from 'lit';
import { html } from 'lit';

import type { Channel } from './channel';
import './elements/home/home-view';
import './elements/paint/paint-view';

export interface Feature {
  name: string;
  label: string;
  /* The feature's element; `files` asks it to open its drawer of files, when it has one */
  render(channel: Channel, files: boolean, closeFiles: () => void): TemplateResult;
  hasFiles?: boolean;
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
];
