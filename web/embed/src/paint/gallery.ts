/* The images kept in this browser (localStorage), for one size of display: saved drawings and imported pictures,
   as PNG. The display keeps only the drawing it shows, and loses it when it restarts (PLAN-WEB, study E1). */

export interface SavedImage {
  id: string;
  name: string;
  png: string;  // data: URL
  saved: number;
}

export class Gallery {
  private readonly key: string;

  constructor(readonly width: number, readonly height: number) {
    this.key = `zilloscope-paint-images-${width}x${height}`;
  }

  list(): SavedImage[] {
    try {
      return JSON.parse(localStorage.getItem(this.key) ?? '[]');
    } catch {
      return [];
    }
  }

  /* Throws when the browser's storage is full */
  add(name: string, pixels: Uint8Array): SavedImage {
    const image = { id: `${Date.now().toString(36)}${Math.random().toString(36).slice(2, 6)}`, name,
      png: toPng(this.width, this.height, pixels), saved: Date.now() };
    this.store([image, ...this.list()]);
    return image;
  }

  rename(id: string, name: string): void {
    this.store(this.list().map((image) => (image.id === id ? { ...image, name } : image)));
  }

  remove(id: string): void {
    this.store(this.list().filter((image) => image.id !== id));
  }

  private store(images: SavedImage[]): void {
    localStorage.setItem(this.key, JSON.stringify(images));
  }
}

/* RGB pixels as a PNG data: URL */
export function toPng(width: number, height: number, pixels: Uint8Array): string {
  const canvas = document.createElement('canvas');
  canvas.width = width;
  canvas.height = height;
  const context = canvas.getContext('2d')!;
  const image = context.createImageData(width, height);
  for (let i = 0; i < width * height; i++) {
    image.data.set(pixels.subarray(i * 3, i * 3 + 3), i * 4);
    image.data[i * 4 + 3] = 255;
  }
  context.putImageData(image, 0, 0);
  return canvas.toDataURL('image/png');
}

/* Any picture (a file, a data: URL) as RGB pixels of the display's size: scaled to fit, centred on black; a picture
   of exactly that size kept pixel for pixel */
export async function toPixels(source: Blob | string, width: number, height: number): Promise<Uint8Array> {
  const url = typeof source === 'string' ? source : URL.createObjectURL(source);
  try {
    const picture = new Image();
    picture.src = url;
    await picture.decode();
    const canvas = document.createElement('canvas');
    canvas.width = width;
    canvas.height = height;
    const context = canvas.getContext('2d', { willReadFrequently: true })!;
    context.fillStyle = '#000';
    context.fillRect(0, 0, width, height);
    const scale = Math.min(width / picture.naturalWidth, height / picture.naturalHeight);
    const w = Math.max(1, Math.round(picture.naturalWidth * scale)), h = Math.max(1, Math.round(picture.naturalHeight * scale));
    context.imageSmoothingEnabled = scale < 1;
    context.imageSmoothingQuality = 'high';
    context.drawImage(picture, Math.floor((width - w) / 2), Math.floor((height - h) / 2), w, h);
    const data = context.getImageData(0, 0, width, height).data;
    const pixels = new Uint8Array(width * height * 3);
    for (let i = 0; i < width * height; i++) {
      const alpha = data[i * 4 + 3] / 255;  // transparent parts on black
      pixels[i * 3] = Math.round(data[i * 4] * alpha);
      pixels[i * 3 + 1] = Math.round(data[i * 4 + 1] * alpha);
      pixels[i * 3 + 2] = Math.round(data[i * 4 + 2] * alpha);
    }
    return pixels;
  } finally {
    if (typeof source !== 'string') URL.revokeObjectURL(url);
  }
}

export function download(name: string, url: string): void {
  const link = document.createElement('a');
  link.href = url;
  link.download = `${name.replace(/[\\/:*?"<>|]+/g, '-')}.png`;
  link.click();
}
