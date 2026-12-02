/* The simulator's E1.31 packets (its built-in sources, tools/stream.ts, record.ts) are those of
   tests/e131-packets/packets.txt, byte for byte, as the cast's and the tests' writers: the display's and the relay's
   readers are checked against the same bytes. */
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

import { e131Packet } from './e131-packets.js';

const hex = (text: string) => Buffer.from(text, 'hex');

test('the shared packets, byte for byte', () => {
  const lines = readFileSync(new URL('../../../tests/e131-packets/packets.txt', import.meta.url), 'utf8')
    .split('\n').filter((line) => line.trim() && !line.startsWith('#'));
  assert.equal(lines.length, 4);
  for (const line of lines) {
    const [name, universe, sequence, options, priority, cid, source, , count, bytes] = line.trim().split(/\s+/);
    const values = Uint8Array.from({ length: Number(count) }, (_, i) => i % 256);
    const header = { cid: hex(cid), sourceName: hex(source).toString('utf8'), priority: Number(priority) };
    const packet = e131Packet(header, Number(universe), Number(sequence), parseInt(options, 16), values);
    assert.equal(packet.toString('hex'), bytes, name);
  }
});
