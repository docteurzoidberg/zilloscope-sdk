import assert from 'node:assert/strict';
import { test } from 'node:test';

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

test('the add-on store deletes, and tells the refusals', async () => {
  const { calls, fetcher } = fakeAddon();
  const store = new AddonStore('http://ha:8771/gallery/zillominee', 35, 25, fetcher);
  await store.remove({ id: 'a1', name: 'cat', saved: 1, png: '' });
  assert.deepEqual(calls.at(-1), { url: 'http://ha:8771/gallery/zillominee/a1', method: 'DELETE', type: undefined });
  await assert.rejects(store.remove({ id: 'missing', name: '', saved: 0, png: '' }), /the add-on refused: no such image/);
  const down = new AddonStore('http://ha:1/gallery/x', 35, 25, (async () => { throw new TypeError('failed'); }) as typeof fetch);
  await assert.rejects(down.list(), /the add-on does not answer/);
});

test('the stores of a display: the add-on only when it has a gallery', () => {
  assert.deepEqual(imageStores(35, 25).map((s) => s.id), ['browser']);
  assert.deepEqual(imageStores(35, 25, 'http://ha:8771/gallery/zillominee/').map((s) => s.id), ['browser', 'addon']);
});
