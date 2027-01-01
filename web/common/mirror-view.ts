/* A mirror drawn on a canvas, for the three places that show one: the Home Assistant card, the home tab of the
   display's page, the simulator's page. Its loop runs only while the canvas is on screen and the page shown (a hidden
   tab of the page, a card scrolled away, a kiosk's screen off): back on screen, the mirror catches up on its own.
   What the mirror cannot know (the paint mode's drawing, a stream's frames) comes from the place, through `override`. */
import type { AssetState } from './assets.js';
import { LedDisplay, type LedSettings } from './display.js';
import type { Mirror } from './mirror.js';

/* What draws: LedDisplay, or a test's stand-in */
export interface Screen {
  setBrightness(value: number): void;
  draw(frame: Uint8Array): void;
}

export interface MirrorViewOptions {
  /* What to draw instead of the mirror's frame, asked at each frame: a frame, 'hold' to leave the screen as it is, or
     undefined for the mirror's own */
  override?: (mirror: Mirror) => Uint8Array | 'hold' | undefined;
  /* Each step the mirror rendered (the simulator compares it with the device) */
  rendered?: (mirror: Mirror, pixels: Uint8Array) => void;
  /* The mirror knows the frame, or no longer does (the paint mode) */
  known?: (known: boolean) => void;
  /* The effect's pack of assets: on its way, missing, or neither any more */
  assets?: (state: AssetState) => void;
  /* Draw at the device's brightness (default); the simulator's page shows the frames as they are */
  brightness?: boolean;
}

type Frames = { request(callback: () => void): number; cancel(id: number): void };
const BROWSER: Frames = { request: (callback) => requestAnimationFrame(callback), cancel: (id) => cancelAnimationFrame(id) };

export class MirrorView {
  mirror?: Mirror;
  screen?: Screen;
  private request = 0;
  private visible = true;
  private observer?: IntersectionObserver;
  private known = true;
  private assets: AssetState = '';
  private drawnStep = -1;  // the mirror's step this view drew last

  constructor(readonly canvas: HTMLCanvasElement, private readonly options: MirrorViewOptions = {},
              private readonly frames: Frames = BROWSER) {}

  /* The display to draw: its mirror and its LED look (the screen made for it, unless one is given) */
  show(mirror: Mirror, look: LedSettings = {}, screen?: Screen): Screen {
    this.mirror = mirror;
    this.screen = screen ?? new LedDisplay(this.canvas, mirror.width, mirror.height, look);
    this.known = true;
    this.assets = '';
    this.drawnStep = -1;
    return this.screen;
  }

  /* The loop runs while the view is on the page */
  start(): void {
    if (typeof IntersectionObserver !== 'undefined' && !this.observer) {
      this.observer = new IntersectionObserver((entries) => {
        this.visible = entries.some((e) => e.isIntersecting);
      });
      this.observer.observe(this.canvas);
    }
    if (!this.request) this.request = this.frames.request(this.frame);
  }

  stop(): void {
    this.frames.cancel(this.request);
    this.request = 0;
    this.observer?.disconnect();
    this.observer = undefined;
  }

  /* On screen and the page shown */
  get showing(): boolean {
    return this.visible && !(typeof document !== 'undefined' && document.hidden);
  }

  /* One frame of the loop (called by the loop; a test calls it itself) */
  readonly frame = (): void => {
    this.request = this.frames.request(this.frame);
    const mirror = this.mirror, screen = this.screen;
    if (!mirror || !screen || !this.showing) return;
    // A shared mirror (MirrorPool) runs each step once: the first view to ask renders it, the others draw its frame.
    const rendered = mirror.render();
    const step = mirror.renderedStep;
    const pixels = rendered ?? (step !== this.drawnStep ? mirror.frame : null);
    this.drawnStep = step;
    const known = mirror.frameKnown;
    if (known !== this.known) {
      this.known = known;
      this.options.known?.(known);
    }
    const assets = this.options.assets ? mirror.assetState : '';
    if (assets !== this.assets) {
      this.assets = assets;
      this.options.assets?.(assets);
    }
    const other = this.options.override?.(mirror);
    if (other === 'hold') {
      // the screen stays as it is
    } else if (other) {
      this.draw(other);
    } else if (pixels) {
      this.draw(pixels);
    }
    if (rendered) this.options.rendered?.(mirror, rendered);
  };

  private draw(frame: Uint8Array): void {
    if (this.options.brightness !== false) this.screen!.setBrightness(this.mirror!.brightness);
    this.screen!.draw(frame);
  }
}
