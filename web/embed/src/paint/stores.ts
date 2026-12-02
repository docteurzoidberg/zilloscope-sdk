/* Where the page keeps images (PLAN-WEB, study E1): this browser always; the add-on's gallery of the display when the
   display names it (zilloscope_web gallery, told by /zilloscope/info), shared by every browser. The same calls for
   both: list, save the pixels, delete, read the pixels back. */
import { Gallery, toPixels, toPng } from './gallery';

export interface StoredImage {
  id: string;
  name: string;
  png: string;  // what an <img> shows: a data: URL, or the add-on's address of the PNG
  saved: number;
}

export interface ImageStore {
  readonly id: string;
  readonly label: string;  // the tab
  readonly title: string;  // the drawer's title
  list(): Promise<StoredImage[]>;
  save(name: string, pixels: Uint8Array): Promise<void>;
  remove(image: StoredImage): Promise<void>;
  pixels(image: StoredImage): Promise<Uint8Array>;
}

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
      this.gallery.add(name, pixels);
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
    const { images } = await answer.json() as { images: { id: string; name: string; saved: number }[] };
    return images.map((image) => ({ ...image, png: `${this.url}/${image.id}` }));
  }

  async save(name: string, pixels: Uint8Array): Promise<void> {
    const png = await (await this.fetcher(toPng(this.width, this.height, pixels))).blob();
    await this.call(`${this.url}?name=${encodeURIComponent(name)}`, { method: 'POST', body: png,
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

export function imageStores(width: number, height: number, gallery?: string): ImageStore[] {
  const stores: ImageStore[] = [new BrowserStore(width, height)];
  if (gallery) stores.push(new AddonStore(gallery.replace(/\/+$/, ''), width, height));
  return stores;
}
