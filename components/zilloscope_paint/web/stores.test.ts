import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

import { StorageType } from 'zilloscope/common/protocol';
import { DeviceStore, MAX_NAME, imageName, sizeText, type StorageChannel } from '../../../web/embed/src/display-images';
import { AddonStore, imageStores } from './stores';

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

test('the add-on store reads the gallery\'s list as the relay writes it (tests/relay-card/vectors.txt)', async () => {
  const line = readFileSync(new URL('../../../tests/relay-card/vectors.txt', import.meta.url), 'utf8').split('\n')
    .find((l) => l.startsWith('gallery_list '));
  assert.ok(line, 'no gallery_list in tests/relay-card/vectors.txt');
  const body = line.replace(/^gallery_list\s+text\s+/, '');
  const store = new AddonStore('http://ha:8771/gallery/mini', 35, 25, (async () => new Response(body)) as typeof fetch);
  assert.deepEqual(await store.list(), [{ id: '19d2a0c4f10', name: 'Café', saved: 1765000000000,
                                          png: 'http://ha:8771/gallery/mini/19d2a0c4f10' }]);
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

/* A fake display with the storage feature, answering as storage_feature.cpp on a memory store: answers with the
   request's number, ITEMS to everyone (0) after a save, and first, before each answer, an ITEMS of another browser's
   change (0) that a request must not take for its answer */
function fakeDisplay(size: number, room = 10) {
  const listeners = new Map<number, Set<(p: Uint8Array, request: number) => void>>();
  const errors = new Set<(code: number, type: number, request: number) => void>();
  const images = new Map<string, { name: string; saved: number; pixels: Uint8Array; otherSize?: boolean }>();
  const state = { busy: false, connected: true };
  const sent: number[] = [];
  let upload: { id: string; name: string; saved: number; data: number[] } | null = null;
  let next = 0;
  const emit = (type: number, payload: Uint8Array, request: number) =>
    queueMicrotask(() => listeners.get(type)?.forEach((l) => l(payload, request)));
  const refuse = (type: number, request: number, code = 5) =>
    queueMicrotask(() => errors.forEach((l) => l(code, type, request)));
  const u32 = (v: number) => { const b = new Uint8Array(4); new DataView(b.buffer).setUint32(0, v, true); return b; };
  const items = () => new TextEncoder().encode(JSON.stringify({ images: [...images].map(([id, i]) =>
    ({ id, name: i.name, saved: i.saved, ...(i.otherSize ? { other_size: true } : {}) })),
  used: images.size * size, total: room * size }));
  const readText = (p: Uint8Array, at: number) => new TextDecoder().decode(p.slice(at + 1, at + 1 + p[at]));
  const channel: StorageChannel = {
    nextRequest: () => (next = next % 255 + 1),
    on: (type, l) => { if (!listeners.has(type)) listeners.set(type, new Set()); listeners.get(type)!.add(l); return () => listeners.get(type)!.delete(l); },
    onError: (l) => { errors.add(l); return () => errors.delete(l); },
    send: (type, p = new Uint8Array(), request = 0) => {
      if (!state.connected) return false;
      sent.push(type);
      answer(type, p, request);
      return true;
    },
  };
  function answer(type: number, p: Uint8Array, request: number): void {
      const view = new DataView(p.buffer, p.byteOffset, p.byteLength);
      emit(StorageType.ITEMS, new TextEncoder().encode('{"images":[],"used":0,"total":0}'), 0);  // another browser's change
      if (type === StorageType.LIST) emit(StorageType.ITEMS, items(), request);
      else if (type === StorageType.SAVE) {
        if (state.busy) return refuse(type, request, 6);
        if (images.size >= room) return refuse(type, request);
        upload = { id: view.getUint32(0, true).toString(16), saved: view.getUint32(0, true), name: readText(p, 4), data: [] };
        emit(StorageType.NEXT, u32(0), request);
      } else if (type === StorageType.DATA) {
        if (!upload || view.getUint32(0, true) !== upload.data.length) return refuse(type, request);
        upload.data.push(...p.slice(4));
        if (upload.data.length === size) {
          images.set(upload.id, { name: upload.name, saved: upload.saved, pixels: new Uint8Array(upload.data) });
          upload = null;
          emit(StorageType.NEXT, u32(size), request);
          emit(StorageType.ITEMS, items(), 0);
        } else emit(StorageType.NEXT, u32(upload.data.length), request);
      } else if (type === StorageType.GET) {
        const id = readText(p, 0), image = images.get(id);
        if (!image || image.otherSize) return refuse(type, request);
        emit(StorageType.IMAGE, new Uint8Array([...text(id), ...image.pixels]), request);
      } else if (type === StorageType.DELETE) {
        if (!images.delete(readText(p, 0))) return refuse(type, request);
        emit(StorageType.ITEMS, items(), request);
      }
  }
  return { channel, images, state, sent };
}
const text = (s: string) => new Uint8Array([s.length, ...new TextEncoder().encode(s)]);

/* The store with thumbnails drawn as text (toPng needs a document: checked in the browser) */
function bareStore(channel: StorageChannel, width: number, height: number): DeviceStore {
  return new DeviceStore(channel, width, height, (_w, _h, pixels) => `png:${pixels[0]}`);
}

test('the display store saves in pieces, reads back, deletes, and tells a full display', async () => {
  const size = 192 * 64 * 3;
  const { channel, images } = fakeDisplay(size, 1);
  const store = bareStore(channel, 192, 64);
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

test('the display store tells another browser\'s upload, and images of another size', async () => {
  const { channel, images, state } = fakeDisplay(3);
  const store = new DeviceStore(channel, 1, 1);
  state.busy = true;
  await assert.rejects(store.save('mine', new Uint8Array(3)), /saving an image from another browser/);
  images.set('old', { name: 'before', saved: 2, pixels: new Uint8Array(12), otherSize: true });
  const [image] = await store.list();  // no thumbnail to draw: no document needed
  assert.deepEqual(image, { id: 'old', name: 'before', saved: 2000, png: '', otherSize: true });
  await assert.rejects(store.pixels(image), /another size of the display/);
});

test('the display store: a request without a connection fails at once, LIST calls in a row make one', async () => {
  const { channel, state, sent } = fakeDisplay(3);
  const store = bareStore(channel, 1, 1);
  state.connected = false;
  const started = Date.now();
  await assert.rejects(store.list(), /not connected/);
  assert.ok(Date.now() - started < 1000, 'not after the 8 s of an answer awaited');
  state.connected = true;
  const saving = store.save('one', new Uint8Array(3));
  const lists = [store.list(), store.list(), store.list()];
  assert.equal(lists[0], lists[2], 'the LIST waiting behind the save is shared');
  await saving;
  await Promise.all(lists);
  assert.deepEqual(sent.filter((type) => type === StorageType.LIST), [StorageType.LIST]);
  await store.list();
  assert.equal(sent.filter((type) => type === StorageType.LIST).length, 2, 'a later call asks again');
});

test('the stores of a display: the display and the add-on only when it has them', () => {
  const { channel } = fakeDisplay(3);
  assert.deepEqual(imageStores(35, 25, { features: ['paint'] }, channel).map((s) => s.id), ['browser']);
  assert.deepEqual(imageStores(35, 25, { features: ['paint', 'storage'], gallery: 'http://ha:8771/gallery/zillominee/' },
    channel).map((s) => s.id), ['browser', 'device', 'addon']);
});

test('image names are cut to the display\'s 64 bytes, between two characters', () => {
  assert.equal(imageName('  night sky  '), 'night sky');
  const long = 'Photo de la cuisine prise depuis le balcon un soir d\'été, à la fraîche';
  const cut = imageName(long);
  assert.ok(new TextEncoder().encode(cut).length <= MAX_NAME && long.startsWith(cut), cut);
  assert.equal(new TextEncoder().encode(imageName('€'.repeat(30))).length, 63, 'a character of 3 bytes is not cut');
  assert.equal(imageName('😀'.repeat(20)), '😀'.repeat(16));
});

test('the display store: the list reads no image; a thumbnail read when asked, once; an unreadable one fails alone', async () => {
  const { channel, images, sent } = fakeDisplay(3);
  const store = bareStore(channel, 1, 1);
  images.set('a', { name: 'one', saved: 1, pixels: Uint8Array.of(7, 0, 0) });
  images.set('b', { name: 'two', saved: 2, pixels: Uint8Array.of(9, 0, 0) });
  const [one, two] = await store.list();
  assert.deepEqual([...sent], [StorageType.LIST], 'names only');
  assert.deepEqual([one.lazy, one.png, two.lazy], [true, '', true]);
  const both = [store.thumbnail(one), store.thumbnail(one)];
  assert.deepEqual(await Promise.all(both), ['png:7', 'png:7']);
  assert.equal(await store.thumbnail(one), 'png:7');
  assert.equal(sent.filter((type) => type === StorageType.GET).length, 1, 'read once, asked twice at once');
  images.delete('b');
  await assert.rejects(store.thumbnail(two), /no such image/);
  const listed = await store.list();
  assert.deepEqual(listed.map((i) => [i.id, i.png, i.lazy]), [['a', 'png:7', undefined]], 'known: shown at once');
});

test('the display store with two volumes: each image\'s volume, each volume\'s room, GET and DELETE name the volume', async () => {
  const items = {
    images: [{ id: '3e8', name: 'card', saved: 1000, volume: 'sd' }, { id: '3e8', name: 'flash', saved: 1000, volume: 'flash' }],
    used: 3, total: 30,
    volumes: [{ name: 'flash', used: 3, total: 60, default: false }, { name: 'sd', used: 3, total: 30, default: true }],
  };
  const sent: { type: number; payload: Uint8Array }[] = [];
  const listeners = new Map<number, (p: Uint8Array, request: number) => void>();
  const channel: StorageChannel = {
    nextRequest: () => 7,
    on: (type, l) => { listeners.set(type, l); return () => listeners.delete(type); },
    onError: () => () => {},
    send: (type, payload = new Uint8Array(), request = 0) => {
      sent.push({ type, payload });
      const answer = type === StorageType.GET
        ? [StorageType.IMAGE, new Uint8Array([3, ...new TextEncoder().encode('3e8'), payload.at(-1)!, 0, 0])] as const
        : [StorageType.ITEMS, new TextEncoder().encode(JSON.stringify(items))] as const;
      queueMicrotask(() => listeners.get(answer[0])?.(answer[1], request));
      return true;
    },
  };
  const store = bareStore(channel, 1, 1);
  const images = await store.list();
  assert.deepEqual(images.map(({ volume }) => volume), ['sd', 'flash']);
  assert.deepEqual(store.room, { used: 3, total: 30 }, 'the default volume\'s room');
  assert.deepEqual(store.volumes.map(({ name, default: chosen }) => [name, chosen]), [['flash', false], ['sd', true]]);
  assert.equal(await store.thumbnail(images[0]), 'png:100', 'sd: its own thumbnail');
  assert.equal(await store.thumbnail(images[1]), 'png:104', 'flash: another one, though the id is the same');
  assert.deepEqual([...sent[1].payload], [3, ...new TextEncoder().encode('3e8'), 2, ...new TextEncoder().encode('sd')]);
  await store.remove(images[1]);
  assert.deepEqual([...sent.at(-1)!.payload], [3, ...new TextEncoder().encode('3e8'), 5, ...new TextEncoder().encode('flash')]);
});

test('a size in the unit that keeps it short', () => {
  assert.deepEqual([0, 24_576, 1_047_552, 1_048_064, 4_194_304, 3_670_016, 157_286_400, 15_914_926_080].map(sizeText),
    ['0 KB', '24 KB', '1023 KB', '1 MB', '4 MB', '3.5 MB', '150 MB', '14.8 GB']);
});
