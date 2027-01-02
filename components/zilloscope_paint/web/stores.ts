/* Where paint keeps images (PLAN-WEB, study E1): this browser always; the display itself when it has a storage
   partition (display-images.ts); the add-on's gallery of the display when the
   display names it (zilloscope_web gallery, told by /zilloscope/info). The last two are shared by every browser.
   The same calls for all: list, save the pixels, delete, read the pixels back. */
import type { ImageStore, StorageChannel, StoredImage } from 'zilloscope/page';
import { DeviceStore, imageName, toPng } from 'zilloscope/page';
import { Gallery, toPixels } from './gallery';

export class BrowserStore implements ImageStore {
  readonly id = 'browser';
  readonly label = 'Browser';
  readonly title = 'Images in this browser';
  private readonly gallery: Gallery;

  constructor(private readonly width: number, private readonly height: number) {
    this.gallery = new Gallery(width, height);
  }

  async list(): Promise<StoredImage[]> {
    return this.gallery.list();
  }

  async save(name: string, pixels: Uint8Array): Promise<void> {
    try {
      this.gallery.add(imageName(name), pixels);
    } catch {
      throw new Error('the browser\'s storage is full: delete some images');
    }
  }

  async remove(image: StoredImage): Promise<void> {
    this.gallery.remove(image.id);
  }

  pixels(image: StoredImage): Promise<Uint8Array> {
    return toPixels(image.png, this.width, this.height);
  }
}

/* The add-on's gallery (addon/relay/src/gallery.rs): GET the list, POST a PNG, GET and DELETE an image */
export class AddonStore implements ImageStore {
  readonly id = 'addon';
  readonly label = 'Add-on';
  readonly title = 'Images in the add-on';

  constructor(private readonly url: string, private readonly width: number, private readonly height: number,
    private readonly fetcher: typeof fetch = fetch.bind(globalThis)) {}

  async list(): Promise<StoredImage[]> {
    const answer = await this.call(this.url);
    // saved: milliseconds since the epoch already (addon/relay/src/gallery.rs)
    const { images } = await answer.json() as { images: { id: string; name: string; saved: number }[] };
    return images.map((image) => ({ ...image, png: `${this.url}/${image.id}` }));
  }

  async save(name: string, pixels: Uint8Array): Promise<void> {
    const png = await (await this.fetcher(toPng(this.width, this.height, pixels))).blob();
    await this.call(`${this.url}?name=${encodeURIComponent(imageName(name))}`, { method: 'POST', body: png,
      headers: { 'Content-Type': 'image/png' } });
  }

  async remove(image: StoredImage): Promise<void> {
    await this.call(`${this.url}/${image.id}`, { method: 'DELETE' });
  }

  /* Read as a blob: an <img> of another origin would taint the canvas toPixels reads */
  async pixels(image: StoredImage): Promise<Uint8Array> {
    return toPixels(await (await this.call(image.png)).blob(), this.width, this.height);
  }

  private async call(url: string, init?: RequestInit): Promise<Response> {
    let answer: Response;
    try {
      answer = await this.fetcher(url, init);
    } catch {
      throw new Error('the add-on does not answer');
    }
    if (!answer.ok) throw new Error(`the add-on refused: ${(await answer.text()).trim() || answer.status}`);
    return answer;
  }
}

export function imageStores(width: number, height: number, info: { gallery?: string; features: string[] },
  channel?: StorageChannel): ImageStore[] {
  const stores: ImageStore[] = [new BrowserStore(width, height)];
  if (channel && info.features.includes('storage')) stores.push(new DeviceStore(channel, width, height));
  if (info.gallery) stores.push(new AddonStore(info.gallery.replace(/\/+$/, ''), width, height));
  return stores;
}
