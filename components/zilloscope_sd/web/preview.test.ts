import assert from 'node:assert/strict';
import { test } from 'node:test';

import { previewOf } from './preview';

const latin = (text: string) => Uint8Array.from(text, (char) => char.charCodeAt(0));
const join = (...parts: Uint8Array[]) => Uint8Array.from(parts.flatMap((part) => [...part]));
const kept = (magic: string, name: string, body: Uint8Array) => {
  const bytes = new TextEncoder().encode(name);
  return join(latin(magic), new Uint8Array(4), Uint8Array.of(bytes.length), bytes, body);
};
const PNG = latin('\x89PNG\r\n\x1a\nrest');
const why = (file: string, bytes: Uint8Array<ArrayBuffer>, whole = true) => {
  const preview = previewOf(file, bytes, 2, whole);
  return preview.kind === 'none' ? preview.why : preview.kind;
};

test('a drawing and an icon, by the name they were given', () => {
  const pixels = Uint8Array.of(1, 2, 3, 4, 5, 6);
  assert.deepEqual(previewOf('0000abcd.zsi', kept('ZSI1', 'Été', pixels), 2), { kind: 'drawing', name: 'Été', pixels });
  assert.deepEqual(previewOf('0000abcd.zsi', kept('ZSF1', 'youtube', PNG), 2),
    { kind: 'picture', name: 'youtube', type: 'image/png', bytes: PNG });
  assert.equal(why('a.zsi', kept('ZSI1', 'x', new Uint8Array(9))), 'A drawing for a display of another size.');
});

test('the pictures a browser draws, whatever their extension', () => {
  const types = { '\xff\xd8\xff\xe0': 'image/jpeg', GIF89a: 'image/gif', 'RIFFabcdWEBPVP8 ': 'image/webp', 'BMabcd\0\0\0\0': 'image/bmp' };
  for (const [head, type] of Object.entries(types)) {
    const preview = previewOf('a.bin', latin(head), 2);
    assert.equal(preview.kind === 'picture' && preview.type, type);
  }
});

test('text: UTF-8, cut anywhere, or an older encoding under a text name', () => {
  assert.deepEqual(previewOf('notes', new TextEncoder().encode('été\n'), 2), { kind: 'text', name: 'notes', text: 'été\n' });
  assert.equal(why('notes', new TextEncoder().encode('été').slice(0, 4), false), 'text');
  assert.deepEqual(previewOf('a.txt', latin('\xe9t\xe9'), 2), { kind: 'text', name: 'a.txt', text: 'été' });
  assert.equal(why('empty.txt', new Uint8Array(0)), 'text');
  assert.match(why('a.bin', latin('\xe9t\xe9')), /No preview/);
  assert.match(why('a.txt', Uint8Array.of(65, 0, 66)), /No preview/);
});

test('damaged files say so', () => {
  for (const [file, bytes] of [
    ['a.png', latin('not a picture')], ['a.zsi', latin('ZSJ1')], ['a.zsi', latin('ZSI1')],
    ['a.zsi', kept('ZSI1', 'x', new Uint8Array(4))], ['a.zsi', kept('ZSF1', 'x', latin('nothing'))],
  ] as [string, Uint8Array<ArrayBuffer>][]) assert.match(why(file, bytes), /damaged/, file);
});
