/* What the page shares with the views of its tabs that are modules of their own (registry.Tab, module): one Lit, one look,
   one set of icons, one client of the display's images, so that a module carries only its own code. A view imports them from here and never from 'lit': in the
   page's sources they are the same files; in a built module this file becomes what the page put in
   globalThis.zilloscopePage (main.ts, ../modules.ts). To change or remove one of these names raises the number of the
   interface, in page.html (the meta zilloscope-page): a module built for another number is refused when the firmware is
   made. To add one does not. Names exported one by one: modules.ts reads them. */
export { LitElement, css, html, nothing } from 'lit';
export { DeviceStore, imageName, sizeText, toPng, volumeLabel } from './display-images';
export { emit } from './events';
export { icons } from './icons';
export { theme } from './style';
