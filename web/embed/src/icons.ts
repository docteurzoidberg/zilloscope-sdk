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
};

export type IconName = keyof typeof icons;
