/* The client of the memory card's files: a call written as the display reads it (tests/card-files/call.txt, read by
   tests/card_http_test.cpp too); the exchange itself is tried on the simulator (simulator/test/card-files.ts). */
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

import { CardError, CardFiles, encodeCall, MAX_FILE, uploadToken } from './card-files';
import { FileOp } from './protocol';

test('a call, byte for byte', () => {
  const shared = readFileSync(new URL('../../tests/card-files/call.txt', import.meta.url), 'utf8')
    .split('\n').find((line) => line && !line.startsWith('#'));
  const call = encodeCall({ op: FileOp.WRITE, replace: true, token: 0x89abcdef, size: 300000, offset: 262144, length: 5,
                            path: '/été/a.bin', to: '/b' }, Uint8Array.of(1, 2, 255));
  assert.equal(Buffer.from(call).toString('hex'), shared);
});

test('a token for each version of a file', () => {
  const token = uploadToken('a.bin', 10, 5);
  assert.equal(uploadToken('a.bin', 10, 5), token);
  for (const other of [uploadToken('b.bin', 10, 5), uploadToken('a.bin', 11, 5), uploadToken('a.bin', 10, 6)])
    assert.notEqual(other, token);
});

test('a file the card cannot hold is refused before anything is sent', async () => {
  await assert.rejects(new CardFiles('http://nowhere.invalid').upload('/a', { size: MAX_FILE + 1 } as Blob, 1),
                       (error) => error instanceof CardError && error.result === 'too_large');
});
