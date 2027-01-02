/* The memory card's files from one end to the other: the client (common/card-files.ts), over HTTP, to the simulated
   device (server/web.ts, zilloscope_sd/card_http.h) and its card, a folder of the host. A file sent and read back, cut
   and gone on with, cancelled, refused; folders; the card taken out; the page of another site.

   npm run test:files                        # the display built (ZS_PROJECT); skipped without the sd capability

   Exit code 1 if a check fails. */
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import type { AddressInfo } from 'node:net';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

import { CARD_FILES_URL, CardError, CardFiles, encodeCall, uploadToken } from '../../common/card-files.js';
import { FileOp } from '../../common/protocol.js';
import { Firmware } from '../server/firmware.js';
import { python } from '../tools/local-env.js';
import { deviceSettings, GENERATED, PROJECT, projectConfig, ROOT, simulatorSettings } from '../server/project.js';

process.env.ZS_WEB_PAGE = 'built';  // no Vite
const { startWeb } = await import('../server/web.js');

const settings = deviceSettings(projectConfig(), simulatorSettings());
const folders = [0, 1].map(() => mkdtempSync(join(tmpdir(), 'zs-files-')));
process.on('exit', () => folders.forEach((folder) => rmSync(folder, { recursive: true, force: true })));
if (settings.web_storage_dir !== undefined) settings.web_storage_dir = folders[0];
settings.web_sd_storage_dir = folders[1];
const card = folders[1];

const firmware = await Firmware.load(settings);
let step = 0;
const tick = () => firmware.step(33, 1_760_000_000_000 + 33 * step++);
tick();
const server = startWeb({ port: 0, name: 'test', width: 1, height: 1, features: [], mirror: '', gallery: '', log: () => {} }, () => firmware);
await new Promise((resolve) => server.listening ? resolve(null) : server.once('listening', resolve));
const ticking = setInterval(tick, 5);
const base = `http://127.0.0.1:${(server.address() as AddressInfo).port}`;
const files = new CardFiles(base);
const refused = (result: string) => (error: unknown) => error instanceof CardError && error.result === result;
const names = async (path: string) => (await files.list(path)).map(({ name, folder }) => name + (folder ? '/' : '')).sort();

try {
  if ((await fetch(base + CARD_FILES_URL, { method: 'POST', body: '-', headers: { 'content-type': 'application/octet-stream' } })).status === 404) {
    console.log(`${PROJECT}: no sd capability, no card's files, skipped`);
    process.exit(0);
  }
  await assert.rejects(files.list('/'), refused('no_card'));
  firmware.capability('sd', true);
  tick();
  assert.ok(existsSync(join(card, 'zilloscope')), 'the card in: its root has the folder of the display');
  // files: own, hidden; all: there, its files only read and removed
  const shown = await names('/');
  const all = shown.length > 0;
  assert.deepEqual(shown, all ? ['zilloscope/'] : [], "the display's own folder");
  const { extensions } = projectConfig() as { extensions?: { sd?: { files?: string } } };
  assert.equal(all, extensions?.sd?.files === 'all', 'as the YAML says');

  const bytes = Uint8Array.from({ length: 700_000 }, (_, i) => (i * 7 + (i >> 8)) & 0xff);
  const token = uploadToken('été.bin', bytes.length, 5);
  const done: number[] = [];
  await files.makeFolder('/Mes été');
  await files.upload('/Mes été/été.bin', new Blob([bytes]), token, false, { progress: (at) => done.push(at) });
  assert.deepEqual(done, [0, 262144, 524288, 700000], 'sent by slices');
  assert.deepEqual(new Uint8Array(readFileSync(join(card, 'Mes été', 'été.bin'))), bytes);
  const [entry] = await files.list('/Mes été');
  assert.equal(entry.name, 'été.bin');
  assert.equal(entry.size, 700_000);
  const back = new Uint8Array(await new Blob(await files.download('/Mes été/été.bin', entry.size)).arrayBuffer());
  assert.deepEqual(back, bytes, 'read back');
  await assert.rejects(files.upload('/Mes été/été.bin', new Blob([bytes]), token), refused('exists'));

  // Cut after a slice: the next time goes on from there
  const cut = new AbortController();
  await assert.rejects(files.upload('/b.bin', new Blob([bytes]), token, false,
                                    { signal: cut.signal, progress: (at) => { if (at) cut.abort(); } }));
  assert.ok(!existsSync(join(card, 'b.bin')) && readdirSync(card).some((name) => name.endsWith('.zspart')), 'its part alone');
  const again: number[] = [];
  await files.upload('/b.bin', new Blob([bytes]), token, false, { progress: (at) => again.push(at) });
  assert.equal(again[0], 262144, 'gone on with');
  assert.deepEqual(new Uint8Array(readFileSync(join(card, 'b.bin'))), bytes);

  // Another file under the same name, cancelled, then sent
  const other = new AbortController();
  await assert.rejects(files.upload('/b.bin', new Blob([bytes.slice(1)]), 9, true,
                                    { signal: other.signal, progress: (at) => { if (at) other.abort(); } }));
  await files.cancelUpload('/b.bin', bytes.length - 1, 9);
  assert.deepEqual(await names('/'), ['Mes été/', 'b.bin', ...shown], 'cancelled: nothing left');
  await files.upload('/b.bin', new Blob(['new']), 10, true);
  assert.equal(readFileSync(join(card, 'b.bin'), 'utf8'), 'new', 'replaced');
  await files.upload('/empty', new Blob([]), 11);
  assert.equal((await files.info('/empty')).size, 0);

  await files.move('/b.bin', '/Mes été/c.bin');
  mkdirSync(join(card, 'many'));
  for (let i = 0; i < 130; i++) writeFileSync(join(card, 'many', `${i}`), 'x');
  assert.equal((await files.list('/many')).length, 130, 'a folder in several pages');
  const count = await files.count('/');
  assert.deepEqual([count.files, count.folders, count.bytes], [133, all ? 4 : 3, 700_133]);
  assert.equal((await files.remove('/many')).files, 130);
  assert.ok(!existsSync(join(card, 'many')));
  await assert.rejects(files.remove('/zilloscope'), refused(all ? 'protected' : 'not_found'));
  await assert.rejects(files.upload('/zilloscope/a', new Blob(['a']), 1), refused('protected'));
  await assert.rejects(files.list('/../'), refused('bad_name'));

  // The packs of assets the display expects on its card (`assets: sd`), made by the build
  const { packs } = await files.packs();
  for (const pack of packs) {
    assert.equal(pack.there, false);
    const file = readFileSync(join(GENERATED, 'assets', `${pack.name}-${pack.digest}.zsp`));
    const altered = new Uint8Array(file);
    altered[altered.length - 1] ^= 1;
    await assert.rejects(files.sendPack(pack, new Blob([altered])), refused('damaged'));
    const cutPack = new AbortController();
    await files.sendPack(pack, new Blob([new Uint8Array(file)]),
                         { signal: cutPack.signal, progress: (at, size) => { if (at && at < size) cutPack.abort(); } })
      .catch(() => files.sendPack(pack, new Blob([new Uint8Array(file)])));
    assert.deepEqual(readFileSync(join(card, pack.path)), file);
    await files.check(pack.path);
  }
  assert.ok((await files.packs()).packs.every(({ there }) => there), 'every pack there');
  if (packs.length) {  // an empty card, and the one command that fills it
    for (const { path } of packs) rmSync(join(card, path));
    const tool = spawn(python(), [join(ROOT, 'tools', 'sd_assets.py'), base.slice('http://'.length)], { stdio: 'inherit' });
    assert.equal(await new Promise((resolve) => tool.on('close', resolve)), 0, 'tools/sd_assets.py');
    assert.ok((await files.packs()).packs.every(({ there }) => there), 'every pack brought by the tool');
  }
  await assert.rejects(files.upload('/zilloscope/assets/other-00000000.zsp', new Blob(['a']), 1), refused('unexpected'));
  mkdirSync(join(card, 'zilloscope', 'assets'), { recursive: true });
  writeFileSync(join(card, 'zilloscope', 'assets', 'old-00000001.zsp'), 'old');
  // Never proposed: the packs expected, a drawing or an icon, the user's files, whatever their names
  for (const path of ['zilloscope/0000abcd.zsi', 'mine.zsp', 'mine.zspart']) writeFileSync(join(card, path), 'kept');
  const { others } = await files.packs();
  assert.deepEqual(others, [{ path: '/zilloscope/assets/old-00000001.zsp', size: 3 }]);
  await files.remove(others[0].path);
  for (const path of ['zilloscope/0000abcd.zsi', 'mine.zsp', 'mine.zspart']) rmSync(join(card, path));
  assert.deepEqual((await files.packs()).others, []);

  // Who may ask
  const call = encodeCall({ op: FileOp.REMOVE, path: '/empty' });
  const post = (headers: Record<string, string>) => fetch(base + CARD_FILES_URL, { method: 'POST', body: call, headers });
  const type = { 'content-type': 'application/octet-stream' };
  assert.equal((await post({ ...type, origin: 'http://elsewhere.example' })).status, 403, 'the page of another site');
  assert.equal((await post({ 'content-type': 'application/x-www-form-urlencoded' })).status, 400, 'a form');
  assert.ok(existsSync(join(card, 'empty')), 'nothing done for them');
  assert.equal((await post({ ...type, origin: base })).status, 200, 'the display\'s own page');

  firmware.capability('sd', false);
  tick();
  await assert.rejects(files.list('/'), refused('no_card'));
  console.log(`${PROJECT}: the card's files over HTTP, ${packs.length} pack(s) of assets sent, OK`);
} finally {
  clearInterval(ticking);
  server.close();
}
process.exit(0);
