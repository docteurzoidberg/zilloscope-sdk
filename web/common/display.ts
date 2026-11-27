/* LED rendering of the RGB888 frames, set by a look: the shape and size of each LED window in the separation grid,
   the colour of an unlit cell (black LED, or a white diffuser lit by the room), the glow around each LED and the
   smoked acrylic over the whole. "Raw" shows the bare pixels. */

export interface LedLook {
  /* Window of each LED in the grid */
  shape: 'square' | 'round';
  /* Window side (or diameter) as a fraction of the pitch, 0.3 .. 1 */
  size: number;
  /* Colour of the separation grid, of an unlit cell (the diffuser seen in the room), as #rrggbb */
  grid: string;
  surface: string;
  /* Glow around the lit LEDs, smoked acrylic over the display: 0 .. 1 */
  glow: number;
  smoke: number;
}

export const LED_PRESETS: Record<string, LedLook> = {
  /* HUB75 panels behind smoked acrylic (Megazillo): rounded square LEDs, black between them, a soft glow */
  panel: { shape: 'square', size: 0.75, grid: '#000000', surface: '#000000', glow: 0.45, smoke: 0.22 },
  /* LEDs behind a black separation grid and white diffusers (Zillominee): one evenly lit square per cell */
  diffuser: { shape: 'square', size: 0.9, grid: '#000000', surface: '#2b2b28', glow: 0.12, smoke: 0 },
};

/* A preset name with optional overrides ({ preset: 'diffuser', size: 0.8 }), as in <project>.simulator.json */
export type LedSettings = Partial<LedLook> & { preset?: string };

export function resolveLook(settings: LedSettings | undefined): LedLook {
  const base = LED_PRESETS[settings?.preset ?? 'panel'] ?? LED_PRESETS.panel;
  const look: LedSettings = { ...base, ...settings };
  delete look.preset;
  const clamp = (value: unknown, low: number, high: number) => Math.min(high, Math.max(low, Number(value)));
  return {
    ...(look as LedLook),
    size: clamp(look.size, 0.3, 1),
    glow: clamp(look.glow, 0, 1),
    smoke: clamp(look.smoke, 0, 1),
  };
}

const CELL = 12;  // device pixels per LED on the page canvas, before CSS scaling

export class LedDisplay {
  raw = false;
  private brightness = 255;
  private look: LedLook;
  private readonly small: HTMLCanvasElement;
  private readonly smallCtx: CanvasRenderingContext2D;
  private readonly image: ImageData;
  private readonly ctx: CanvasRenderingContext2D;
  private grid: CanvasPattern;

  constructor(private readonly canvas: HTMLCanvasElement, private readonly width: number,
              private readonly height: number, look: LedSettings = {}) {
    canvas.width = width * CELL;
    canvas.height = height * CELL;
    this.ctx = canvas.getContext('2d')!;
    this.small = document.createElement('canvas');
    this.small.width = width;
    this.small.height = height;
    this.smallCtx = this.small.getContext('2d')!;
    this.image = this.smallCtx.createImageData(width, height);
    this.look = resolveLook(look);
    this.grid = this.makeGrid();
  }

  get currentLook(): LedLook {
    return { ...this.look };
  }

  /* Changes some parameters of the look, or switches to a preset ({ preset: 'panel' }) */
  setLook(look: LedSettings): void {
    this.look = resolveLook(look.preset ? look : { ...this.look, ...look });
    this.grid = this.makeGrid();
  }

  /* The device's panel brightness (0..255). Mirrors do not dim: only 0 (display off or 0 %) shows black. */
  setBrightness(value: number): void {
    this.brightness = value;
  }

  /* One grid cell: the separation grid with a transparent LED window. */
  private makeGrid(): CanvasPattern {
    const cell = document.createElement('canvas');
    cell.width = cell.height = CELL;
    const c = cell.getContext('2d')!;
    c.fillStyle = this.look.grid;
    c.fillRect(0, 0, CELL, CELL);
    c.globalCompositeOperation = 'destination-out';
    const side = this.look.size * CELL, offset = (CELL - side) / 2;
    c.beginPath();
    if (this.look.shape === 'round') c.arc(CELL / 2, CELL / 2, side / 2, 0, 2 * Math.PI);
    else c.roundRect(offset, offset, side, side, side * 0.12);
    c.fill();
    return this.ctx.createPattern(cell, 'repeat')!;
  }

  draw(frame: Uint8Array): void {
    const data = this.image.data;
    const gain = this.brightness > 0 ? 1 : 0;
    for (let i = 0, j = 0; i < frame.length; i += 3, j += 4) {
      data[j] = frame[i] * gain;
      data[j + 1] = frame[i + 1] * gain;
      data[j + 2] = frame[i + 2] * gain;
      data[j + 3] = 255;
    }
    this.smallCtx.putImageData(this.image, 0, 0);
    const ctx = this.ctx, look = this.look;
    const w = this.canvas.width, h = this.canvas.height;
    ctx.imageSmoothingEnabled = false;
    ctx.globalCompositeOperation = 'source-over';
    ctx.globalAlpha = 1;
    ctx.filter = 'none';
    if (this.raw) {
      ctx.drawImage(this.small, 0, 0, w, h);
      return;
    }
    // Unlit cells show the surface (black LED or diffuser); a lit LED adds its light to it.
    ctx.fillStyle = look.surface;
    ctx.fillRect(0, 0, w, h);
    ctx.globalCompositeOperation = 'lighter';
    ctx.drawImage(this.small, 0, 0, w, h);
    ctx.globalCompositeOperation = 'source-over';
    ctx.fillStyle = this.grid;
    ctx.fillRect(0, 0, w, h);
    if (look.glow > 0) {
      ctx.save();
      ctx.globalCompositeOperation = 'lighter';
      ctx.globalAlpha = look.glow;
      ctx.filter = `blur(${CELL * 0.6}px)`;
      ctx.imageSmoothingEnabled = true;
      ctx.drawImage(this.small, 0, 0, w, h);
      ctx.restore();
    }
    if (look.smoke > 0) {
      // Smoked acrylic: deep blacks, a faint diagonal sheen.
      const sheen = look.smoke / 0.22;
      ctx.fillStyle = `rgba(8, 8, 6, ${look.smoke})`;
      ctx.fillRect(0, 0, w, h);
      const gradient = ctx.createLinearGradient(0, 0, w, h);
      gradient.addColorStop(0, `rgba(255,255,255,${0.05 * sheen})`);
      gradient.addColorStop(0.45, 'rgba(255,255,255,0)');
      gradient.addColorStop(1, `rgba(255,255,255,${0.02 * sheen})`);
      ctx.fillStyle = gradient;
      ctx.fillRect(0, 0, w, h);
    }
  }
}
