/* The packs of assets a mirror module asks for (assets.ts), handed to a module that only notes its calls. */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { assetsFolder, assetsFrom, parseAssetRequests, serveAssets, type AssetFetcher, type AssetModule } from './assets';

function module(requests: string, memory = 64) {
  const calls: unknown[][] = [];
  const m = {
    HEAPU8: new Uint8Array(0),
    _malloc: (size: number) => {
      if (size > memory) return 0;
      m.HEAPU8 = new Uint8Array(memory);  // grown: the views taken before are not it
      return 8;
    },
    ccall: (name: string, _ret: unknown, _types: unknown, args: unknown[] = []) => {
      if (name === 'zsm_asset_requests') return requests;
      calls.push([name, ...args]);
      return name === 'zsm_asset_bytes' ? 'ok' : undefined;
    },
  };
  return { m: m as unknown as AssetModule, calls, memory: () => m.HEAPU8 };
}

const serve = async (m: AssetModule, fetcher?: AssetFetcher) => {
  const outcomes: string[] = [];
  await serveAssets(m, fetcher, ({ name }, outcome) => outcomes.push(`${name} ${outcome}`));
  return outcomes;
};

test('the requests of a module', () => {
  assert.deepEqual(parseAssetRequests('fighters\t7f1278f1\t952188\n'), [{ name: 'fighters', digest: '7f1278f1', size: 952188 }]);
  assert.deepEqual(parseAssetRequests(''), []);
  assert.deepEqual(parseAssetRequests(undefined), []);
});

test('a pack brought: written in the module\'s memory, which it keeps', async () => {
  const { m, calls, memory } = module('p\t0000abcd\t4\n');
  const asked: string[] = [];
  assert.deepEqual(await serve(m, async ({ name, digest }) => { asked.push(`${name}-${digest}`); return Uint8Array.of(1, 2, 3, 4); }), ['p ok']);
  assert.deepEqual(asked, ['p-0000abcd']);
  assert.deepEqual(calls, [['zsm_asset_bytes', 'p', 8, 4]]);
  assert.deepEqual([...memory().subarray(8, 12)], [1, 2, 3, 4]);
});

test('the packs of a folder: named by their digest; an answer that is not one', async (t) => {
  const asked: string[] = [];
  t.mock.method(globalThis, 'fetch', async (url: string) => {
    asked.push(url);
    return url.startsWith('/a/') ? new Response(Uint8Array.of(1, 2)) : new Response(null, { status: 404 });
  });
  const request = { name: 'p', digest: '0000abcd', size: 2 };
  assert.deepEqual([...await assetsFrom('/a/')(request)], [1, 2]);
  await assert.rejects(assetsFrom('/b/')(request), /HTTP 404 \(\/b\/p-0000abcd\)/);
  assert.deepEqual(asked, ['/a/p-0000abcd', '/b/p-0000abcd']);
  // Beside the module, whoever serves it
  assert.equal(assetsFolder('/zilloscope/mirror.js'), '/zilloscope/assets/');
  assert.equal(assetsFolder('/local/zilloscope/megazillo.js?v=1a/b&abi=5'), '/local/zilloscope/assets/');
  assert.equal(assetsFolder('http://pc:8123/megazillo.js'), 'http://pc:8123/assets/');
});

test('bytes at hand: given before anything else runs', () => {
  const { m, calls } = module('p\t0000abcd\t4\n');
  void serveAssets(m, () => new Uint8Array(4));
  assert.deepEqual(calls, [['zsm_asset_bytes', 'p', 8, 4]]);
});

test('a pack that cannot be brought: the module is told, whatever the reason', async () => {
  const failed = [['zsm_asset_failed', 'p']];
  for (const [fetcher, memory, outcome] of [
    [async () => { throw new Error('HTTP 404'); }, 64, 'p failed: HTTP 404'],
    [undefined, 64, 'p failed: nowhere to ask'],
    [async () => new Uint8Array(3), 64, 'p failed: 3 bytes, 4 expected'],
    [async () => new Uint8Array(4), 2, 'p failed: out of memory'],
  ] as Array<[AssetFetcher | undefined, number, string]>) {
    const { m, calls } = module('p\t0000abcd\t4\n', memory);
    assert.deepEqual(await serve(m, fetcher), [outcome]);
    assert.deepEqual(calls, failed);
  }
});
