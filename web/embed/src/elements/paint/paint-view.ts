/* The paint feature of the page: draw on the display from the browser (PLAN-WEB, step W7, mockup E). This element
   lays out its parts and ties them together: the display (paint-screen) in the middle, the toolbox (paint-toolbox) on
   the left, at the bottom on a phone; the tool's options (paint-options) above, the colours (paint-colors) below; the
   images kept in this browser in a drawer (paint-files). It turns the gestures into operations (encode.ts, shapes.ts)
   drawn by the session, which keeps every browser on the display's drawing (session.ts). */
import { LitElement, css, html } from 'lit';

import { Canvas, Writer, apply, type Point, type Rgb } from '../../../../common/paint';
import { type Channel, ErrorCode } from '../../channel';
import { theme } from '../../style';
import { imageOps, pixelOps, runOps, strokeOps } from '../../paint/encode';
import { Gallery, download, toPixels, toPng, type SavedImage } from '../../paint/gallery';
import { History } from '../../paint/history';
import type { Colors } from './paint-colors';
import type { CellEvent, PaintScreen } from './paint-screen';
import { PaintSession, Type } from '../../paint/session';
import { ellipsePoints, ellipseRuns, floodRuns, rectPoints, rectRuns } from '../../paint/shapes';
import { MAX_SIZE, TOOLS, hexOf, rgbOf, tool, usesSize, type ToolId } from '../../paint/tools';
import './paint-colors';
import './paint-files';
import './paint-options';
import './paint-screen';
import './paint-toolbox';

const SETTINGS_KEY = 'zilloscope-paint-settings';

/* A gesture under way: a stroke (its points not drawn yet), or a shape being dragged */
interface Gesture {
  tool: ToolId;
  color: Rgb;
  start: Point;
  last: Point;
  pending: Point[];
  before: Uint8Array;
}

export class PaintView extends LitElement {
  static properties = {
    channel: { attribute: false },
    filesOpen: { type: Boolean, attribute: 'files-open', reflect: true },
    tool: { state: true },
    size: { state: true },
    filled: { state: true },
    primary: { state: true },
    secondary: { state: true },
    grid: { state: true },
    hover: { state: true },
    status: { state: true },
    images: { state: true },
  };

  declare channel: Channel;
  declare filesOpen: boolean;
  declare tool: ToolId;
  declare size: number;
  declare filled: boolean;
  declare primary: string;
  declare secondary: string;
  declare grid: boolean;
  declare hover: Point | null;
  declare status: string;
  declare images: SavedImage[];

  private session!: PaintSession;
  private gallery!: Gallery;
  private history = new History();
  private gesture: Gesture | null = null;
  private preview: Uint8Array | null = null;
  private frame = 0;
  private unlisten: (() => void)[] = [];

  constructor() {
    super();
    this.filesOpen = false;
    this.tool = 'pencil';
    this.size = 2;
    this.filled = false;
    this.primary = 'f83800';
    this.secondary = '000000';
    this.grid = true;
    this.hover = null;
    this.status = '';
    this.images = [];
    try {
      Object.assign(this, JSON.parse(localStorage.getItem(SETTINGS_KEY) ?? '{}'));
    } catch { /* first visit */ }
  }

  connectedCallback(): void {
    super.connectedCallback();
    const { width, height } = this.channel.info;
    this.session ??= new PaintSession(width, height, { send: (type, payload) => this.channel.send(type, payload) },
      () => performance.now());
    this.gallery ??= new Gallery(width, height);
    this.images = this.gallery.list();
    this.session.onchange = () => this.showDrawing();
    for (const type of [Type.ACK, Type.CANVAS, Type.DRAWN])
      this.unlisten.push(this.channel.on(type, (payload) => this.session.receive(type, payload)));
    this.unlisten.push(this.channel.onError((code, type) => {
      if (type < Type.OPS || type > Type.DRAWN) return;
      this.status = code === ErrorCode.REFUSED ? 'the display refused the drawing: is its paint mode there?' : `error ${code}`;
      this.session.refused();
    }));
    this.unlisten.push(this.channel.onConnect(() => this.session.connected()));
    const timer = setInterval(() => {
      this.session.tick();
      // Without the WebSocket, the other browsers' drawing comes only when asked for
      if (this.channel.state === 'http' && this.session.idle && !this.gesture) this.session.requestCanvas();
    }, 2000);
    this.unlisten.push(() => clearInterval(timer));
    const keys = (event: KeyboardEvent) => this.onKey(event);
    window.addEventListener('keydown', keys);
    this.unlisten.push(() => window.removeEventListener('keydown', keys));
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    for (const stop of this.unlisten.splice(0)) stop();
  }

  firstUpdated(): void {
    this.showDrawing();
  }

  updated(changed: Map<string, unknown>): void {
    if (['tool', 'size', 'filled', 'primary', 'secondary', 'grid'].some((key) => changed.has(key))) {
      const { tool, size, filled, primary, secondary, grid } = this;
      localStorage.setItem(SETTINGS_KEY, JSON.stringify({ tool, size, filled, primary, secondary, grid }));
    }
  }

  private get screen(): PaintScreen {
    return this.renderRoot.querySelector('zs-paint-screen')!;
  }

  /* The drawing (or the shape being dragged on a copy of it) to the screen, the stroke's new points sent first */
  private showDrawing(): void {
    if (this.frame) return;
    this.frame = requestAnimationFrame(() => {
      this.frame = 0;
      this.flushStroke();
      this.screen?.show(this.preview ?? this.session.canvas.data);
    });
  }

  // ---- gestures

  private colorFor(button: number): Rgb {
    return this.tool === 'eraser' ? [0, 0, 0] : rgbOf(button === 2 ? this.secondary : this.primary);
  }

  private onCellDown({ cell, button }: CellEvent): void {
    const canvas = this.session.canvas;
    if (this.tool === 'picker') {
      const color = hexOf(canvas.get(cell[0], cell[1]));
      if (button === 2) this.secondary = color;
      else this.primary = color;
      this.status = `picked #${color}`;
      return;
    }
    const before = canvas.data.slice();
    const color = this.colorFor(button);
    if (this.tool === 'fill') {
      this.session.draw(runOps(color, floodRuns(canvas, cell[0], cell[1])));
      this.history.record(before, canvas.data);
      this.requestUpdate();
      return;
    }
    this.gesture = { tool: this.tool, color, start: cell, last: cell, pending: [], before };
    if (tool(this.tool).shape) this.showShape(cell);
    else this.session.draw(strokeOps(this.size, color, [cell]));
  }

  private onCellMove({ cell }: CellEvent): void {
    this.hover = cell;
    const gesture = this.gesture;
    if (!gesture) return;
    if (tool(gesture.tool).shape) {
      this.showShape(cell);
    } else {
      gesture.pending.push(cell);
      this.showDrawing();  // the points go out at the next frame: a stroke per frame
    }
  }

  private onCellUp(): void {
    const gesture = this.gesture;
    if (!gesture) return;
    if (tool(gesture.tool).shape) {
      this.preview = null;
      this.session.draw(this.shapeOps(gesture.start, gesture.last, gesture.color));
    } else {
      this.flushStroke();
    }
    this.gesture = null;
    this.history.record(gesture.before, this.session.canvas.data);
    this.requestUpdate();
    this.showDrawing();
  }

  private flushStroke(): void {
    const gesture = this.gesture;
    if (!gesture || gesture.pending.length === 0) return;
    this.session.draw(strokeOps(this.size, gesture.color, [gesture.last, ...gesture.pending]));
    gesture.last = gesture.pending[gesture.pending.length - 1];
    gesture.pending = [];
  }

  private shapeOps(a: Point, b: Point, color: Rgb): Uint8Array[] {
    if (this.tool === 'line') return strokeOps(this.size, color, [a, b]);
    if (this.tool === 'rect') return this.filled ? runOps(color, rectRuns(a, b)) : strokeOps(this.size, color, rectPoints(a, b));
    return this.filled ? runOps(color, ellipseRuns(a, b)) : strokeOps(this.size, color, ellipsePoints(a, b));
  }

  /* The shape being dragged, on a copy of the drawing (sent when released) */
  private showShape(p: Point): void {
    const gesture = this.gesture!;
    gesture.last = p;
    const copy = new Canvas(this.session.canvas.width, this.session.canvas.height);
    copy.data.set(this.session.canvas.data);
    for (const op of this.shapeOps(gesture.start, p, gesture.color)) apply(copy, op);
    this.preview = copy.data;
    this.showDrawing();
  }

  // ---- actions on the whole drawing, each one undoable

  private change(ops: Uint8Array[]): void {
    const before = this.session.canvas.data.slice();
    this.session.draw(ops);
    this.history.record(before, this.session.canvas.data);
    this.requestUpdate();
  }

  private undo(): void {
    const pixels = this.history.undo(this.session.canvas.data);
    if (pixels) this.session.draw(pixelOps(this.session.canvas, pixels));
    this.requestUpdate();
  }

  private redo(): void {
    const pixels = this.history.redo(this.session.canvas.data);
    if (pixels) this.session.draw(pixelOps(this.session.canvas, pixels));
    this.requestUpdate();
  }

  private clear(): void {
    const writer = new Writer();
    writer.clear([0, 0, 0]);
    this.change([writer.bytes]);
    this.status = 'display cleared';
  }

  /* A whole picture shown on the display */
  private show(pixels: Uint8Array, name: string): void {
    this.change(imageOps(this.session.canvas, pixels));
    this.status = `"${name}" on the display`;
  }

  // ---- images kept in this browser

  private save(): void {
    const name = `Drawing ${new Date().toLocaleString()}`;
    try {
      this.gallery.add(name, this.session.canvas.data);
      this.images = this.gallery.list();
      this.status = `saved as "${name}"`;
    } catch {
      this.status = 'the browser\'s storage is full: delete some images';
    }
  }

  private async importFile(file: File): Promise<void> {
    const { width, height } = this.channel.info;
    try {
      const pixels = await toPixels(file, width, height);
      const name = file.name.replace(/\.[^.]+$/, '');
      this.show(pixels, name);
      this.gallery.add(name, pixels);
      this.images = this.gallery.list();
    } catch {
      this.status = `"${file.name}" cannot be read as a picture`;
    }
  }

  private exportPng(): void {
    const { width, height, name } = this.channel.info;
    download(`${name} ${new Date().toISOString().slice(0, 19).replace('T', ' ')}`, toPng(width, height, this.session.canvas.data));
  }

  private async showImage(image: SavedImage): Promise<void> {
    const { width, height } = this.channel.info;
    this.show(await toPixels(image.png, width, height), image.name);
  }

  private deleteImage(image: SavedImage): void {
    this.gallery.remove(image.id);
    this.images = this.gallery.list();
  }

  /* The drawer is opened from the page's top bar: closed here, the page is told */
  private closeFiles(): void {
    this.filesOpen = false;
    this.dispatchEvent(new CustomEvent('files-closed', { bubbles: true, composed: true }));
  }

  // ---- keyboard

  private onKey(event: KeyboardEvent): void {
    if (!this.isConnected || !this.checkVisibility()) return;  // the tab is hidden
    const target = event.composedPath()[0] as HTMLElement;  // inside the shadow roots
    if (target.closest?.('input, textarea, select')) return;
    const key = event.key.toLowerCase();
    if (event.ctrlKey || event.metaKey) {
      if (key === 'z' || key === 'y') {
        event.preventDefault();
        if (key === 'y' || event.shiftKey) this.redo();
        else this.undo();
      }
      return;
    }
    if (event.altKey) return;
    const shortcut = TOOLS.find((t) => t.key.toLowerCase() === key);
    if (shortcut) this.tool = shortcut.id;
    else if (key === 'x') [this.primary, this.secondary] = [this.secondary, this.primary];
    else if (event.key === '[' || event.key === ']') this.size = Math.max(1, Math.min(MAX_SIZE, this.size + (event.key === ']' ? 1 : -1)));
    else if (event.key === 'Escape') this.closeFiles();
  }

  render() {
    const { width, height } = this.channel.info;
    const t = tool(this.tool);
    const sized = usesSize(t, this.filled);
    return html`<div class="work">
      <zs-paint-options class="options" .tool=${this.tool} .size=${this.size} .filled=${this.filled}
        @size-change=${(e: CustomEvent<number>) => (this.size = e.detail)}
        @filled-change=${(e: CustomEvent<boolean>) => (this.filled = e.detail)}></zs-paint-options>
      <zs-paint-screen class="screen" .width=${width} .height=${height} .grid=${this.grid}
        .cursor=${this.gesture ? null : this.hover} .cursorSize=${sized ? this.size : 0}
        @cell-down=${(e: CustomEvent<CellEvent>) => this.onCellDown(e.detail)}
        @cell-move=${(e: CustomEvent<CellEvent>) => this.onCellMove(e.detail)}
        @cell-up=${this.onCellUp} @cell-leave=${() => (this.hover = null)}></zs-paint-screen>
      <div class="status">
        <span class="coords">${this.hover ? `x ${this.hover[0]}, y ${this.hover[1]}` : ''}</span>
        <span>${t.name}${sized ? ` · size ${this.size}` : ''}</span>
        <span class="message">${this.status}</span>
      </div>
      <zs-paint-colors class="colors" .primary=${this.primary} .secondary=${this.secondary}
        @colors-change=${(e: CustomEvent<Colors>) => ({ primary: this.primary, secondary: this.secondary } = e.detail)}></zs-paint-colors>
      <zs-paint-toolbox class="toolbox" .tool=${this.tool} .grid=${this.grid}
        .canUndo=${this.history.canUndo} .canRedo=${this.history.canRedo}
        @tool-select=${(e: CustomEvent<ToolId>) => (this.tool = e.detail)}
        @undo=${this.undo} @redo=${this.redo} @clear=${this.clear}
        @grid-toggle=${() => (this.grid = !this.grid)}></zs-paint-toolbox>
    </div>
    <zs-paint-files class="files" ?hidden=${!this.filesOpen} .images=${this.images}
      @image-save=${this.save} @image-export=${this.exportPng}
      @image-import=${(e: CustomEvent<File>) => this.importFile(e.detail)}
      @image-show=${(e: CustomEvent<SavedImage>) => this.showImage(e.detail)}
      @image-delete=${(e: CustomEvent<SavedImage>) => this.deleteImage(e.detail)}
      @files-closed=${(e: Event) => { e.stopPropagation(); this.closeFiles(); }}></zs-paint-files>`;
  }

  static styles = [theme, css`
    /* Dark whatever the theme ESPHome's tab sets on the page (the native controls follow color-scheme) */
    :host { display: block; position: relative; height: 100%; min-height: 0; color-scheme: dark; }

    /* A grid: the toolbox in the left column; options, display, status line and colours stacked in the right one */
    .work { height: 100%; display: grid; grid-template-columns: auto minmax(0, 1fr);
      grid-template-rows: auto minmax(0, 1fr) auto auto; gap: 14px 28px; padding: 22px 28px 20px 16px; }
    .work > * { grid-column: 2; min-width: 0; }
    .options { grid-row: 1; justify-self: center; }
    .screen { grid-row: 2; }
    .status { grid-row: 3; }
    .colors { grid-row: 4; justify-self: center; width: min(100%, 880px); }
    .toolbox { grid-column: 1; grid-row: 1 / -1; align-self: center; }

    .status { display: flex; gap: 18px; color: var(--dim); font-size: 11px; padding: 0 6px; text-transform: uppercase; }
    .status .coords { min-width: 100px; }
    .status .message { text-transform: none; font-weight: 400; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }

    .files { position: absolute; top: 16px; right: 16px; bottom: 16px; width: 270px; z-index: 5; }

    /* A phone: the toolbox at the bottom, above the colours */
    @media (max-width: 860px) {
      .work { grid-template-columns: minmax(0, 1fr); gap: 14px; padding: 16px 10px 10px; }
      .work > * { grid-column: 1; }
      .toolbox { grid-row: 3; justify-self: center; max-width: 100%; }
      .status { display: none; }
      .files { left: 10px; right: 10px; width: auto; }
    }
  `];
}

customElements.define('zs-paint', PaintView);
