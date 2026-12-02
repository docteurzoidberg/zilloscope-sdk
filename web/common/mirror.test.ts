/* The mirror's side of its module (mirror.ts): the version of the calls, checked before anything is called; the
   display header of a display state. */
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

import { MIRROR_ABI, Mirror } from './mirror';

/* A module answering the calls the mirror makes at its creation; `abi`: its zsm_abi, none for an older module */
function module(abi?: number) {
  const calls: string[] = [];
  const m: Record<string, unknown> = {
    HEAPU8: new Uint8Array(0),
    ccall: (name: string) => {
      calls.push(name);
      return ({ zsm_abi: abi, zsm_init: 1, zsm_width: 35, zsm_height: 25, zsm_step_ms: 33 } as Record<string, unknown>)[name];
    },
  };
  if (abi !== undefined) m._zsm_abi = () => abi;
  return { factory: async () => m, calls };
}

test('the version of the calls: the module\'s is this code\'s', () => {
  const source = readFileSync(new URL('../../sim/mirror/mirror.cpp', import.meta.url), 'utf8');
  assert.equal(Number(/int zsm_abi\(\) \{ return (\d+); \}/.exec(source)?.[1]), MIRROR_ABI);
});

test('a module of another version: refused before any other call, with what to do', async () => {
  const other = module(MIRROR_ABI + 1);
  await assert.rejects(Mirror.create(other.factory), /a mirror module of version 2, this code calls version 1: copy the modules/);
  assert.deepEqual(other.calls, ['zsm_abi']);
  const same = module(MIRROR_ABI);
  assert.equal((await Mirror.create(same.factory)).width, 35);
  const older = module(undefined);
  assert.equal((await Mirror.create(older.factory)).height, 25, 'older than zsm_abi: version 1');
  assert.ok(!older.calls.includes('zsm_abi'));
});

test('the display header of a display state', () => {
  assert.deepEqual(Mirror.header('2;zillominee;35;25;abc;0;main;0;clock;;0;0;0;0;255;1;1'),
                   { project: 'zillominee', width: 35, height: 25, fingerprint: 'abc' });
  assert.equal(Mirror.header('1;main;clock'), undefined, 'an older display state');
  assert.equal(Mirror.header('2;zillominee;35'), undefined, 'cut');
  assert.equal(Mirror.header(undefined), undefined);
});
