import assert from 'node:assert/strict';
import { test } from 'node:test';

import { AddonStore, DeviceStore, StorageType, imageStores, type StorageChannel } from './stores';

/* A fake add-on: records the requests, answers as gallery.rs */
function fakeAddon() {
  const calls: { url: string; method: string; type?: string }[] = [];
  const fetcher = (async (url: string, init?: RequestInit) => {
    calls.push({ url, method: init?.method ?? 'GET', type: (init?.headers as Record<string, string> | undefined)?.['Content-Type'] });
    if (url.endsWith('/zillominee') && !init) {
      return new Response(JSON.stringify({ width: 35, height: 25, images: [{ id: 'a1', name: 'cat', saved: 1 }] }));
    }
    if (url.endsWith('/missing')) return new Response('no such image\n', { status: 404 });
    return new Response(null, { status: init?.method === 'POST' ? 201 : 204 });
  }) as typeof fetch;
  return { calls, fetcher };
}

test('the add-on store lists with the PNG addresses', async () => {
  const { fetcher } = fakeAddon();
  const store = new AddonStore('http://ha:8771/gallery/zillominee', 35, 25, fetcher);
  assert.deepEqual(await store.list(), [{ id: 'a1', name: 'cat', saved: 1, png: 'http://ha:8771/gallery/zillominee/a1' }]);
});

test('the add-on store deletes, and tells the refusals', async () => {
  const { calls, fetcher } = fakeAddon();
  const store = new AddonStore('http://ha:8771/gallery/zillominee', 35, 25, fetcher);
  await store.remove({ id: 'a1', name: 'cat', saved: 1, png: '' });
  assert.deepEqual(calls.at(-1), { url: 'http://ha:8771/gallery/zillominee/a1', method: 'DELETE', type: undefined });
  await assert.rejects(store.remove({ id: 'missing', name: '', saved: 0, png: '' }), /the add-on refused: no such image/);
  const down = new AddonStore('http://ha:1/gallery/x', 35, 25, (async () => { throw new TypeError('failed'); }) as typeof fetch);
  await assert.rejects(down.list(), /the add-on does not answer/);
});

/* A fake display with the storage feature, answering as storage_feature.cpp on a memory store */
function fakeDisplay(size: number, room = 10) {
  const listeners = new Map<number, Set<(p: Uint8Array) => void>>();
  const errors = new Set<(code: number, type: number) => void>();
  const images = new Map<string, { name: string; saved: number; pixels: Uint8Array }>();
  let upload: { id: string; name: string; saved: number; data: number[] } | null = null;
  const emit = (type: number, payload: Uint8Array) => queueMicrotask(() => listeners.get(type)?.forEach((l) => l(payload)));
  const refuse = (type: number) => queueMicrotask(() => errors.forEach((l) => l(5, type)));
  const u32 = (v: number) => { const b = new Uint8Array(4); new DataView(b.buffer).setUint32(0, v, true); return b; };
  const items = () => new TextEncoder().encode(JSON.stringify({ images: [...images].map(([id, i]) => ({ id, name: i.name, saved: i.saved })),
    used: images.size * size, total: room * size }));
  const readText = (p: Uint8Array, at: number) => new TextDecoder().decode(p.slice(at + 1, at + 1 + p[at]));
  const channel: StorageChannel = {
    on: (type, l) => { if (!listeners.has(type)) listeners.set(type, new Set()); listeners.get(type)!.add(l); return () => listeners.get(type)!.delete(l); },
    onError: (l) => { errors.add(l); return () => errors.delete(l); },
    send: (type, p = new Uint8Array()) => {
      const view = new DataView(p.buffer, p.byteOffset, p.byteLength);
      if (type === StorageType.LIST) emit(StorageType.ITEMS, items());
      else if (type === StorageType.SAVE) {
        if (images.size >= room) return refuse(type);
        upload = { id: view.getUint32(0, true).toString(16), saved: view.getUint32(0, true), name: readText(p, 4), data: [] };
        emit(StorageType.NEXT, u32(0));
      } else if (type === StorageType.DATA) {
        if (!upload || view.getUint32(0, true) !== upload.data.length) return refuse(type);
        upload.data.push(...p.slice(4));
        if (upload.data.length === size) {
          images.set(upload.id, { name: upload.name, saved: upload.saved, pixels: new Uint8Array(upload.data) });
          upload = null;
          emit(StorageType.NEXT, u32(size));
          emit(StorageType.ITEMS, items());
        } else emit(StorageType.NEXT, u32(upload.data.length));
      } else if (type === StorageType.GET) {
        const id = readText(p, 0), image = images.get(id);
        if (!image) return refuse(type);
        emit(StorageType.IMAGE, new Uint8Array([...text(id), ...image.pixels]));
      } else if (type === StorageType.DELETE) {
        if (!images.delete(readText(p, 0))) return refuse(type);
        emit(StorageType.ITEMS, items());
      }
    },
  };
  return { channel, images };
}
const text = (s: string) => new Uint8Array([s.length, ...new TextEncoder().encode(s)]);

test('the display store saves in pieces, reads back, deletes, and tells a full display', async () => {
  const size = 192 * 64 * 3;
  const { channel, images } = fakeDisplay(size, 1);
  const store = new DeviceStore(channel, 192, 64);
  // toPng needs a document: the thumbnails are checked in the browser, here the pixels
  (store as unknown as { images: (b: Uint8Array) => Promise<unknown> }).images = async (b) =>
    JSON.parse(new TextDecoder().decode(b)).images;
  const pixels = new Uint8Array(size).map((_, i) => i % 251);
  await store.save('night sky', pixels);
  assert.equal(images.size, 1);
  const [image] = await store.list();
  assert.equal(image.name, 'night sky');
  assert.deepEqual(await store.pixels({ ...image, png: '' }), pixels);
  await assert.rejects(store.save('another', pixels), /no room left/);
  await store.remove({ ...image, png: '' });
  assert.equal(images.size, 0);
  await assert.rejects(store.pixels({ ...image, png: '' }), /no such image/);
});

test('the stores of a display: the display and the add-on only when it has them', () => {
  const { channel } = fakeDisplay(3);
  assert.deepEqual(imageStores(35, 25, { features: ['paint'] }, channel).map((s) => s.id), ['browser']);
  assert.deepEqual(imageStores(35, 25, { features: ['paint', 'storage'], gallery: 'http://ha:8771/gallery/zillominee/' },
    channel).map((s) => s.id), ['browser', 'device', 'addon']);
});
