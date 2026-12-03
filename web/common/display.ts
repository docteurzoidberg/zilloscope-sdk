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
  // A value that is not a number (a typo in the card's YAML) keeps the preset's: NaN would draw nothing
  const clamp = (value: unknown, fallback: number, low: number, high: number) => {
    const number = Number(value);
    return Math.min(high, Math.max(low, Number.isFinite(number) ? number : fallback));
  };
  return {
    ...(look as LedLook),
    shape: look.shape === 'round' ? 'round' : 'square',
    size: clamp(look.size, base.size, 0.3, 1),
    glow: clamp(look.glow, base.glow, 0, 1),
    smoke: clamp(look.smoke, base.smoke, 0, 1),
  };
}

const CELL = 12;  // device pixels per LED on the page canvas, before CSS scaling
const GLOW_CELL = 3;  // pixels per LED of the glow, blurred small then scaled up: the blur costs 16 times less

/* A canvas of its own, for a layer drawn once */
function layer(width: number, height: number): [HTMLCanvasElement, CanvasRenderingContext2D] {
  const canvas = document.createElement('canvas');
  canvas.width = width;
  canvas.height = height;
  return [canvas, canvas.getContext('2d')!];
}

/* The frames drawn on a canvas, at CELL pixels per LED. What never changes (the grid, the smoked acrylic and its
   sheen) is drawn once in layers of its own; the glow is blurred at GLOW_CELL pixels per LED; a frame equal to the
   last one is not drawn again. Measured on a PC, Megazillo (192 x 64, panel look): 30 frames a second before, the
   blur of the whole canvas at each frame being most of it. */
export class LedDisplay {
  private brightness = 255;
  private look: LedLook;
  private readonly small: HTMLCanvasElement;
  private readonly smallCtx: CanvasRenderingContext2D;
  private readonly image: ImageData;
  private readonly ctx: CanvasRenderingContext2D;
  private readonly glow: HTMLCanvasElement;
  private readonly glowCtx: CanvasRenderingContext2D;
  private grid!: CanvasPattern;
  private smoke?: HTMLCanvasElement;
  private rawShown = false;
  /* The last frame drawn and how, to skip the same one */
  private last = new Uint8Array(0);
  private stale = true;

  constructor(private readonly canvas: HTMLCanvasElement, private readonly width: number,
              private readonly height: number, look: LedSettings = {}) {
    canvas.width = width * CELL;
    canvas.height = height * CELL;
    this.ctx = canvas.getContext('2d')!;
    [this.small, this.smallCtx] = layer(width, height);
    this.image = this.smallCtx.createImageData(width, height);
    [this.glow, this.glowCtx] = layer(width * GLOW_CELL, height * GLOW_CELL);
    this.look = resolveLook(look);
    this.makeLayers();
  }

  /* The bare pixels, without the look */
  get raw(): boolean {
    return this.rawShown;
  }

  set raw(on: boolean) {
    if (on !== this.rawShown) this.stale = true;
    this.rawShown = on;
  }

  get currentLook(): LedLook {
    return { ...this.look };
  }

  /* Changes some parameters of the look, or switches to a preset ({ preset: 'panel' }) */
  setLook(look: LedSettings): void {
    this.look = resolveLook(look.preset ? look : { ...this.look, ...look });
    this.makeLayers();
  }

  /* The device's panel brightness (0..255). Mirrors do not dim: only 0 (display off or 0 %) shows black. */
  setBrightness(value: number): void {
    if ((value > 0) !== (this.brightness > 0)) this.stale = true;
    this.brightness = value;
  }

  private makeLayers(): void {
    this.grid = this.makeGrid();
    this.smoke = this.makeSmoke();
    this.stale = true;
  }

  /* One grid cell: the separation grid with a transparent LED window. */
  private makeGrid(): CanvasPattern {
    const [cell, c] = layer(CELL, CELL);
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

  /* Smoked acrylic: deep blacks, a faint diagonal sheen; one layer (source-over composes in any grouping) */
  private makeSmoke(): HTMLCanvasElement | undefined {
    const smoke = this.look.smoke;
    if (smoke <= 0) return undefined;
    const w = this.canvas.width, h = this.canvas.height;
    const [canvas, c] = layer(w, h);
    const sheen = smoke / 0.22;
    c.fillStyle = `rgba(8, 8, 6, ${smoke})`;
    c.fillRect(0, 0, w, h);
    const gradient = c.createLinearGradient(0, 0, w, h);
    gradient.addColorStop(0, `rgba(255,255,255,${0.05 * sheen})`);
    gradient.addColorStop(0.45, 'rgba(255,255,255,0)');
    gradient.addColorStop(1, `rgba(255,255,255,${0.02 * sheen})`);
    c.fillStyle = gradient;
    c.fillRect(0, 0, w, h);
    return canvas;
  }

  /* false when the frame is the one already drawn, the same way */
  draw(frame: Uint8Array): boolean {
    if (!this.stale && frame.length === this.last.length && equal(frame, this.last)) return false;
    if (this.last.length !== frame.length) this.last = new Uint8Array(frame.length);
    this.last.set(frame);
    this.stale = false;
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
    if (this.rawShown) {
      ctx.drawImage(this.small, 0, 0, w, h);
      return true;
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
      // The LEDs blurred by as many LEDs as on the full canvas (0.6 of one), at a quarter of its pixels
      const g = this.glowCtx, gw = this.glow.width, gh = this.glow.height;
      g.globalCompositeOperation = 'copy';
      g.filter = `blur(${GLOW_CELL * 0.6}px)`;
      g.imageSmoothingEnabled = true;
      g.drawImage(this.small, 0, 0, gw, gh);
      ctx.save();
      ctx.globalCompositeOperation = 'lighter';
      ctx.globalAlpha = look.glow;
      ctx.imageSmoothingEnabled = true;
      ctx.drawImage(this.glow, 0, 0, w, h);
      ctx.restore();
    }
    if (this.smoke) ctx.drawImage(this.smoke, 0, 0);
    return true;
  }
}

function equal(a: Uint8Array, b: Uint8Array): boolean {
  for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) return false;
  return true;
}
