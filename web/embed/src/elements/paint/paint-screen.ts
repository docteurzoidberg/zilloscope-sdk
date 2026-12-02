/* The display in the page: its pixels as LEDs (apart when `grid` is set), as big as its box allows, the brush
   outlined under the pointer; the pointer told in the display's pixels.
   Events: cell-down (detail: { cell, button }), cell-move (detail: { cell }), cell-up, cell-leave. */
import { LitElement, css, html, type PropertyValues } from 'lit';

import type { Point, Rgb } from '../../../../common/paint';
import { emit } from '../../events';
import { theme } from '../../style';

export interface CellEvent {
  cell: Point;
  button: number;
}

const UNLIT: Rgb = [16, 18, 26];  // an LED turned off, as the display shows it: dark, not the page's black
const BORDER = 16;  // the canvas's border and outline

export class PaintScreen extends LitElement {
  static properties = {
    width: { type: Number },
    height: { type: Number },
    grid: { type: Boolean },
    cursor: { attribute: false },
    cursorSize: { type: Number },
  };

  declare width: number;
  declare height: number;
  declare grid: boolean;
  /* The pixel under the pointer, outlined by a brush of cursorSize (0: no outline) */
  declare cursor: Point | null;
  declare cursorSize: number;

  private pixels: Uint8Array | null = null;
  private cell = 8;  // in the screen's own pixels
  private frame = 0;
  private offscreen = document.createElement('canvas');
  private image?: ImageData;  // the pixels, one per LED: kept while the size stays
  private resize = new ResizeObserver(() => this.layout());
  private last: Point | null = null;

  constructor() {
    super();
    this.width = 1;
    this.height = 1;
    this.grid = true;
    this.cursor = null;
    this.cursorSize = 0;
  }

  /* The pixels to show (RGB, rows from the top), drawn at the next frame */
  show(pixels: Uint8Array): void {
    this.pixels = pixels;
    this.repaint();
  }

  private repaint(): void {
    if (!this.frame) this.frame = requestAnimationFrame(() => this.paint());
  }

  connectedCallback(): void {
    super.connectedCallback();
    this.resize.observe(this);
  }

  disconnectedCallback(): void {
    super.disconnectedCallback();
    this.resize.disconnect();
  }

  /* A new size lays the canvas out again; the pointer or the grid only repaint it (the canvas is not resized: that
     would reallocate it, at each cell the pointer crosses) */
  updated(changed: PropertyValues<this>): void {
    if (changed.has('width') || changed.has('height')) this.layout();
    else this.repaint();
  }

  private get canvas(): HTMLCanvasElement {
    return this.renderRoot.querySelector('canvas')!;
  }

  private layout(): void {
    const canvas = this.renderRoot.querySelector('canvas');
    if (!canvas) return;
    const box = this.getBoundingClientRect();
    // The size on the page (CSS pixels, whole LEDs when there is room), and the canvas in the screen's own pixels
    let scale = Math.min((box.width - BORDER) / this.width, (box.height - BORDER) / this.height);
    if (scale >= 2) scale = Math.floor(scale);
    scale = Math.max(0.5, scale);
    this.cell = Math.max(1, Math.round(scale * devicePixelRatio));
    // Set only when it changes: setting it, even to the same value, reallocates and clears the canvas
    if (canvas.width !== this.width * this.cell) canvas.width = this.width * this.cell;
    if (canvas.height !== this.height * this.cell) canvas.height = this.height * this.cell;
    canvas.style.width = `${this.width * scale}px`;
    canvas.style.height = `${this.height * scale}px`;
    this.paint();
  }

  private paint(): void {
    cancelAnimationFrame(this.frame);
    this.frame = 0;
    const { width, height, cell, pixels } = this;
    if (!pixels) return;
    const off = this.offscreen.getContext('2d')!;
    if (this.image?.width !== width || this.image.height !== height) {
      this.offscreen.width = width;
      this.offscreen.height = height;
      this.image = off.createImageData(width, height);
    }
    const data = this.image.data;
    for (let i = 0, j = 0; i < width * height * 3; i += 3, j += 4) {
      const r = pixels[i], g = pixels[i + 1], b = pixels[i + 2];
      const lit = (r | g | b) !== 0;
      data[j] = lit ? r : UNLIT[0];
      data[j + 1] = lit ? g : UNLIT[1];
      data[j + 2] = lit ? b : UNLIT[2];
      data[j + 3] = 255;
    }
    off.putImageData(this.image, 0, 0);

    const context = this.canvas.getContext('2d')!;
    context.imageSmoothingEnabled = false;
    context.drawImage(this.offscreen, 0, 0, width * cell, height * cell);
    if (this.grid && cell >= 4 * devicePixelRatio) {
      const gap = Math.max(1, Math.round(cell * 0.12));
      context.fillStyle = '#000';
      for (let x = 0; x < width; x++) context.fillRect(x * cell, 0, gap, height * cell);
      for (let y = 0; y < height; y++) context.fillRect(0, y * cell, width * cell, gap);
    }
    if (this.cursor && this.cursorSize > 0) {
      const size = this.cursorSize, low = -Math.trunc((size - 1) / 2);
      const line = Math.max(1, Math.round(devicePixelRatio * 2));
      context.strokeStyle = '#f8b800';
      context.lineWidth = line;
      context.strokeRect((this.cursor[0] + low) * cell + line / 2, (this.cursor[1] + low) * cell + line / 2,
        size * cell - line, size * cell - line);
    }
  }

  private cellAt(event: PointerEvent): Point {
    const box = this.canvas.getBoundingClientRect();
    return [Math.min(this.width - 1, Math.max(0, Math.floor(((event.clientX - box.left) / box.width) * this.width))),
      Math.min(this.height - 1, Math.max(0, Math.floor(((event.clientY - box.top) / box.height) * this.height)))];
  }

  private down(event: PointerEvent): void {
    if (event.button !== 0 && event.button !== 2) return;
    event.preventDefault();
    this.canvas.setPointerCapture(event.pointerId);
    this.last = this.cellAt(event);
    emit<CellEvent>(this, 'cell-down', { cell: this.last, button: event.button });
  }

  private move(event: PointerEvent): void {
    const cell = this.cellAt(event);
    if (this.last && this.last[0] === cell[0] && this.last[1] === cell[1]) return;
    this.last = cell;
    emit<CellEvent>(this, 'cell-move', { cell, button: event.button });
  }

  render() {
    return html`<canvas @pointerdown=${this.down} @pointermove=${this.move}
      @pointerup=${() => emit(this, 'cell-up')} @pointercancel=${() => emit(this, 'cell-up')}
      @pointerleave=${() => { this.last = null; emit(this, 'cell-leave'); }}
      @contextmenu=${(e: Event) => e.preventDefault()}></canvas>`;
  }

  static styles = [theme, css`
    :host { display: flex; align-items: center; justify-content: center; min-height: 120px; }
    canvas { display: block; cursor: crosshair; touch-action: none; border: 4px solid var(--dark);
      outline: 4px solid var(--ink); box-shadow: 10px 10px 0 var(--dark); }
    @media (max-width: 860px) {
      canvas { box-shadow: 6px 6px 0 var(--dark); }
    }
  `];
}

customElements.define('zs-paint-screen', PaintScreen);
