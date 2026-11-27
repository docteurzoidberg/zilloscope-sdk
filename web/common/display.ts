/* LED rendering of the RGB888 frames: each pixel is a square LED seen through the black honeycomb grid and the
   smoked acrylic (30 % transmission), with a soft glow. "Raw" shows the bare pixels. */

const CELL = 8;  // device pixels per LED on the page canvas, before CSS scaling

export class LedDisplay {
  raw = false;
  private brightness = 255;
  private readonly small: HTMLCanvasElement;
  private readonly smallCtx: CanvasRenderingContext2D;
  private readonly image: ImageData;
  private readonly ctx: CanvasRenderingContext2D;
  private readonly grid: CanvasPattern;

  constructor(private readonly canvas: HTMLCanvasElement, private readonly width: number,
              private readonly height: number) {
    canvas.width = width * CELL;
    canvas.height = height * CELL;
    this.ctx = canvas.getContext('2d')!;
    this.small = document.createElement('canvas');
    this.small.width = width;
    this.small.height = height;
    this.smallCtx = this.small.getContext('2d')!;
    this.image = this.smallCtx.createImageData(width, height);
    this.grid = this.makeGrid();
  }

  /* The device's panel brightness (0..255). Mirrors do not dim: only 0 (display off or 0 %) shows black. */
  setBrightness(value: number): void {
    this.brightness = value;
  }

  /* One honeycomb cell: transparent rounded LED window, black walls. */
  private makeGrid(): CanvasPattern {
    const cell = document.createElement('canvas');
    cell.width = cell.height = CELL;
    const c = cell.getContext('2d')!;
    c.fillStyle = '#000';
    c.fillRect(0, 0, CELL, CELL);
    c.globalCompositeOperation = 'destination-out';
    c.beginPath();
    c.roundRect(1, 1, CELL - 2, CELL - 2, 1.5);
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
    const ctx = this.ctx;
    const w = this.canvas.width, h = this.canvas.height;
    ctx.imageSmoothingEnabled = false;
    ctx.globalCompositeOperation = 'source-over';
    ctx.filter = 'none';
    ctx.fillStyle = '#000';
    ctx.fillRect(0, 0, w, h);
    ctx.drawImage(this.small, 0, 0, w, h);
    if (this.raw) return;
    ctx.fillStyle = this.grid;
    ctx.fillRect(0, 0, w, h);
    // Glow through the diffusing skin.
    ctx.save();
    ctx.globalCompositeOperation = 'lighter';
    ctx.globalAlpha = 0.45;
    ctx.filter = `blur(${CELL * 0.9}px)`;
    ctx.imageSmoothingEnabled = true;
    ctx.drawImage(this.small, 0, 0, w, h);
    ctx.restore();
    // Smoked acrylic: deep blacks, a faint diagonal sheen.
    ctx.fillStyle = 'rgba(8, 8, 6, 0.22)';
    ctx.fillRect(0, 0, w, h);
    const sheen = ctx.createLinearGradient(0, 0, w, h);
    sheen.addColorStop(0, 'rgba(255,255,255,0.05)');
    sheen.addColorStop(0.45, 'rgba(255,255,255,0)');
    sheen.addColorStop(1, 'rgba(255,255,255,0.02)');
    ctx.fillStyle = sheen;
    ctx.fillRect(0, 0, w, h);
  }
}
