/* The page's icons: 24 x 24, stroked with the current colour */
import { svg, type SVGTemplateResult } from 'lit';

const icon = (body: SVGTemplateResult) => svg`<svg viewBox="0 0 24 24" width="22" height="22" fill="none"
  stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${body}</svg>`;

export const icons = {
  pencil: icon(svg`<path d="M4 20l1-4.5L15.5 5a2.1 2.1 0 0 1 3 3L8 18.5z"/><path d="M13.5 7l3 3"/><path d="M4 20l4.5-1"/>`),
  eraser: icon(svg`<path d="M7.5 19.5l-3.6-3.6a1.8 1.8 0 0 1 0-2.6l8.9-8.9a1.8 1.8 0 0 1 2.6 0l4.3 4.3a1.8 1.8 0 0 1 0 2.6l-8.3 8.2z"/><path d="M8.5 9.5l6.5 6.5"/><path d="M11 19.5h9"/>`),
  fill: icon(svg`<path d="M4.5 11.5l7-7 7.5 7.5-6.2 6.2a2 2 0 0 1-2.8 0L4.5 12.7z"/><path d="M4.5 11.8h14"/><path d="M20.5 15.5s1.5 1.9 1.5 3a1.5 1.5 0 0 1-3 0c0-1.1 1.5-3 1.5-3z"/>`),
  picker: icon(svg`<path d="M14.5 6.5l3 3"/><path d="M16.2 3.8a2.3 2.3 0 0 1 3.3 0l.7.7a2.3 2.3 0 0 1 0 3.3l-2.2 2.2-4-4z"/><path d="M13.6 8.4L5.5 16.5 4 20l3.5-1.5 8.1-8.1"/>`),
  line: icon(svg`<path d="M5.5 18.5l13-13"/><circle cx="5" cy="19" r="1.6"/><circle cx="19" cy="5" r="1.6"/>`),
  rect: icon(svg`<rect x="3.5" y="6" width="17" height="12" rx="1"/>`),
  ellipse: icon(svg`<ellipse cx="12" cy="12" rx="8.5" ry="6.5"/>`),
  undo: icon(svg`<path d="M9 14L4 9l5-5"/><path d="M4 9h10.5a5.5 5.5 0 0 1 0 11H11"/>`),
  redo: icon(svg`<path d="M15 14l5-5-5-5"/><path d="M20 9H9.5a5.5 5.5 0 0 0 0 11H13"/>`),
  clear: icon(svg`<path d="M4 7h16"/><path d="M9.5 7V4.5h5V7"/><path d="M6.5 7l.9 12.5h9.2L17.5 7"/><path d="M10 11v5"/><path d="M14 11v5"/>`),
  swap: icon(svg`<path d="M7 4L4 7l3 3"/><path d="M4 7h11a5 5 0 0 1 5 5"/><path d="M17 20l3-3-3-3"/><path d="M20 17H9a5 5 0 0 1-5-5"/>`),
  grid: icon(svg`<rect x="3.5" y="3.5" width="17" height="17" rx="1"/><path d="M3.5 9.2h17M3.5 14.8h17M9.2 3.5v17M14.8 3.5v17"/>`),
  save: icon(svg`<path d="M5 4h11l3 3v13H5z"/><path d="M8 4v5h7V4"/><path d="M8 20v-6h8v6"/>`),
  import: icon(svg`<path d="M12 4v11"/><path d="M7.5 10.5L12 15l4.5-4.5"/><path d="M4.5 16.5v2a1.5 1.5 0 0 0 1.5 1.5h12a1.5 1.5 0 0 0 1.5-1.5v-2"/>`),
  export: icon(svg`<path d="M12 15V4"/><path d="M7.5 8.5L12 4l4.5 4.5"/><path d="M4.5 16.5v2a1.5 1.5 0 0 0 1.5 1.5h12a1.5 1.5 0 0 0 1.5-1.5v-2"/>`),
  trash: icon(svg`<path d="M5 7h14"/><path d="M7 7l.8 12h8.4L17 7"/>`),
  close: icon(svg`<path d="M6 6l12 12M18 6L6 18"/>`),
  sun: icon(svg`<circle cx="12" cy="12" r="4"/><path d="M12 2.5v2.5M12 19v2.5M2.5 12H5M19 12h2.5M5.3 5.3l1.8 1.8M16.9 16.9l1.8 1.8M5.3 18.7l1.8-1.8M16.9 7.1l1.8-1.8"/>`),
  moon: icon(svg`<path d="M20 14.5A8.5 8.5 0 0 1 9.5 4a8.5 8.5 0 1 0 10.5 10.5z"/>`),
  pause: icon(svg`<path d="M8 5v14M16 5v14"/>`),
  play: icon(svg`<path d="M7 4.5v15l12-7.5z"/>`),
  stop: icon(svg`<rect x="6" y="6" width="12" height="12" rx="1"/>`),
  home: icon(svg`<path d="M3.5 11L12 4l8.5 7"/><path d="M6 9.5V20h12V9.5"/><path d="M10 20v-5.5h4V20"/>`),
  clock: icon(svg`<circle cx="12" cy="12" r="8.5"/><path d="M12 7v5l3.5 2"/>`),
  weather: icon(svg`<circle cx="9" cy="8.5" r="3"/><path d="M9 2.5v1.2M3 8.5h1.2M4.8 4.3l.9.9M13.2 4.3l-.9.9"/><path d="M7.5 19.5h10a3.5 3.5 0 0 0 .2-7 5 5 0 0 0-9.5 1.3A2.9 2.9 0 0 0 7.5 19.5z"/>`),
  effects: icon(svg`<path d="M4 20L15 9"/><path d="M13 7l4 4"/><path d="M18 3v3M16.5 4.5h3M6 4v2M5 5h2M19.5 14v2M18.5 15h2"/>`),
  stream: icon(svg`<circle cx="12" cy="11" r="1.8"/><path d="M8.5 7.5a5 5 0 0 0 0 7M15.5 7.5a5 5 0 0 1 0 7M5.5 4.5a9 9 0 0 0 0 13M18.5 4.5a9 9 0 0 1 0 13"/><path d="M12 13v8"/>`),
  mode: icon(svg`<rect x="3.5" y="5.5" width="17" height="13" rx="1"/><path d="M7 15l3-3 2.5 2.5L17 10"/>`),
  power: icon(svg`<path d="M12 3.5v8"/><path d="M7 6.5a7 7 0 1 0 10 0"/>`),
  bulb: icon(svg`<path d="M9 17.5h6M10 20.5h4"/><path d="M8.5 14.5a6 6 0 1 1 7 0c-.7.6-1 1.4-1 2.3v.7h-5v-.7c0-.9-.3-1.7-1-2.3z"/>`),
  message: icon(svg`<path d="M4 5h16v11H9l-5 4z"/><path d="M8 9h8M8 12.5h5"/>`),
  chip: icon(svg`<rect x="6.5" y="6.5" width="11" height="11" rx="1"/><path d="M9.5 3v3.5M14.5 3v3.5M9.5 17.5V21M14.5 17.5V21M3 9.5h3.5M3 14.5h3.5M17.5 9.5H21M17.5 14.5H21"/>`),
};

export type IconName = keyof typeof icons;
