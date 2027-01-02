/* The display's web page as the simulator serves it (web.ts), on a stand-in firmware: the HTTP fallback framed as on
   the device, its refusals, TOO_LONG on the WebSocket, the channel's broadcast; and the files the simulator's Vite
   servers refuse to serve (WB1). */
import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import type { Server } from 'node:http';
import { createServer } from 'node:http';
import type { AddressInfo } from 'node:net';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { after, before, test } from 'node:test';

import { createServer as createViteServer } from 'vite';
import { WebSocket } from 'ws';

import { MAX_MESSAGE, MAX_SLICE } from '../../common/protocol';
import { DENIED_FILES } from './access';
import type { Firmware, WebMessage } from './firmware';

const HTTP_CLIENT = -2;
const received: [number, number[]][] = [];
const closed: number[] = [];
const firmware = {
  webProtocol: 2,
  webInfo: (name: string, port: number, gallery: string) => JSON.stringify({ name, port, gallery }),
  web(client: number, data: Uint8Array): WebMessage[] {
    received.push([client, [...data]]);
    if (client === HTTP_CLIENT) {
      return [{ to: HTTP_CLIENT, except: 0, data: Uint8Array.of(7, 8, 9) }, { to: HTTP_CLIENT, except: 0, data: Uint8Array.of(1) }];
    }
    return [{ to: -1, except: client, data }];  // to every other client
  },
  asset: (file: string) => file === 'mosaic-0000abcd' ? Uint8Array.of(90, 83, 80, 49) : undefined,
  route: (name: string, body: Uint8Array) => name !== 'files' ? undefined
    : body[0] === 3 ? { status: 200, type: 'application/octet-stream', body: body.slice(1) }
    : { status: 409, type: 'application/json', body: Buffer.from('{"result":"no_card"}') },
  webClosed: (client: number): WebMessage[] => { closed.push(client); return []; },
  webPending: (): WebMessage[] => [],
} as unknown as Firmware;

const opened: WebSocket[] = [];
let server: Server;
let base = '';
before(async () => {
  process.env.ZS_WEB_PAGE = 'built';  // no Vite: the page as the firmware embeds it
  process.env.ZS_PROJECT ??= 'testbed';
  const { startWeb } = await import('./web');
  server = startWeb({ port: 0, name: 'test', width: 35, height: 25, features: [], mirror: '/nowhere.mjs', gallery: '',
                      log: () => {} }, () => firmware);
  await new Promise((resolve) => server.listening ? resolve(null) : server.once('listening', resolve));
  base = `127.0.0.1:${(server.address() as AddressInfo).port}`;
});
after(() => {
  for (const ws of opened) ws.terminate();  // left open by a test that failed, the server would never close
  return new Promise((resolve) => server.close(resolve));
});

const post = (body: BodyInit | undefined, type?: string) => fetch(`http://${base}/zilloscope/message`, {
  method: 'POST', body, headers: type ? { 'content-type': type } : {},
});

test('the HTTP fallback: the answers framed by their length, as on the device; bad bodies refused unread', async () => {
  received.length = 0;
  const answer = await post(Uint8Array.of(2, 1, 0), 'application/octet-stream');
  assert.equal(answer.status, 200);
  assert.deepEqual([...new Uint8Array(await answer.arrayBuffer())], [3, 0, 7, 8, 9, 1, 0, 1]);
  assert.deepEqual(received, [[HTTP_CLIENT, [2, 1, 0]]]);
  assert.equal((await post(Uint8Array.of(1))).status, 400, 'no content type');
  assert.equal((await post('a=1', 'application/x-www-form-urlencoded')).status, 400, 'a form');
  assert.equal((await post(new Uint8Array(0), 'application/octet-stream')).status, 400, 'empty');
  assert.equal((await post(new Uint8Array(MAX_MESSAGE + 1), 'application/octet-stream')).status, 413);
  assert.equal(received.length, 1, 'none of them reached the channel');
});

test('the page, the info and nothing else', async () => {
  const page = await fetch(`http://${base}/`);
  assert.equal(page.headers.get('content-type'), 'text/html');
  assert.match(await page.text(), /<html/i);
  assert.deepEqual(await (await fetch(`http://${base}/zilloscope/info`)).json(), { name: 'test', port: 0, gallery: '' });
  assert.equal((await fetch(`http://${base}/zilloscope/mirror.js`)).status, 404, 'no mirror module built');
  assert.equal((await fetch(`http://${base}/@fs/etc/hostname`)).status, 404);
});

test('a pack of assets, kept for ever; another name or version: not found', async () => {
  const pack = await fetch(`http://${base}/zilloscope/assets/mosaic-0000abcd`);
  assert.equal(pack.status, 200);
  assert.match(pack.headers.get('cache-control') ?? '', /max-age=31536000, immutable/);
  assert.deepEqual([...new Uint8Array(await pack.arrayBuffer())], [90, 83, 80, 49]);
  for (const other of ['mosaic-0000abce', 'mosaic', '', '../info'])
    assert.equal((await fetch(`http://${base}/zilloscope/assets/${other.replace('/', '%2F')}`)).status, 404, other);
});

test('an extension\'s route: a request with its answer, refused to the pages of other sites', async () => {
  const ask = (body: BodyInit, headers: Record<string, string> = { 'content-type': 'application/octet-stream' }) =>
    fetch(`http://${base}/zilloscope/files`, { method: 'POST', body, headers });
  const other = (name: string, method = 'POST') => fetch(`http://${base}/zilloscope/${name}`,
    { method, body: method === 'POST' ? Uint8Array.of(3) : undefined, headers: { 'content-type': 'application/octet-stream' } });
  const bytes = await ask(Uint8Array.of(3, 1, 2));
  assert.equal(bytes.headers.get('content-type'), 'application/octet-stream');
  assert.deepEqual([...new Uint8Array(await bytes.arrayBuffer())], [1, 2]);
  const refused = await ask(Uint8Array.of(1));
  assert.equal(refused.status, 409);
  assert.deepEqual(await refused.json(), { result: 'no_card' });
  assert.equal((await other('unknown')).status, 404, 'a route the display has not');
  assert.equal((await other('files', 'GET')).status, 404, 'POST only');
  assert.equal((await ask(new Uint8Array(MAX_SLICE + 4096).fill(3))).status, 200, 'a whole slice');
  assert.equal((await ask(new Uint8Array((1 << 20) + 1).fill(3))).status, 413, 'longer than the simulator holds');
  assert.equal((await ask('a=1', { 'content-type': 'application/x-www-form-urlencoded' })).status, 400, 'a form');
  const type = { 'content-type': 'application/octet-stream' };
  assert.equal((await ask(Uint8Array.of(3), { ...type, origin: 'http://elsewhere.example' })).status, 403);
  assert.equal((await ask(Uint8Array.of(3), { ...type, origin: `http://${base}` })).status, 200, 'its own page');
});

function open(): Promise<{ ws: WebSocket; messages: number[][] }> {
  const ws = new WebSocket(`ws://${base}/ws`);
  opened.push(ws);
  const messages: number[][] = [];
  ws.on('message', (data: Buffer) => messages.push([...data]));
  return new Promise((resolve, reject) => { ws.once('open', () => resolve({ ws, messages })); ws.once('error', reject); });
}
/* Waits for what the other end does in its own time, longer on a busy machine. */
async function until(done: () => boolean, what: string): Promise<void> {
  for (const end = Date.now() + 10_000; !done();) {
    assert.ok(Date.now() < end, what);
    await new Promise((resolve) => setTimeout(resolve, 5));
  }
}

test('the WebSocket: binary messages to the channel, its broadcast to the others; text ignored; too long: TOO_LONG, closed', async () => {
  const a = await open(), b = await open();
  received.length = 0;
  a.ws.send(Uint8Array.of(2, 5, 0));
  a.ws.send('text');
  await until(() => b.messages.length > 0, 'the broadcast to the other client');
  const [sender] = received[0];
  assert.deepEqual(b.messages, [[2, 5, 0]]);
  assert.deepEqual(a.messages, [], 'not sent back to the sender');
  const shut = new Promise((resolve) => a.ws.once('close', resolve));
  a.ws.send(new Uint8Array(MAX_MESSAGE + 1).fill(9));
  await shut;
  await until(() => closed.includes(sender), 'the channel told of the closed client');
  assert.equal(received.length, 2, 'the text frame, sent between the two, is not the channel\'s');
  const [, tooLong] = received[1];
  assert.equal(tooLong.length, 3 + MAX_MESSAGE, 'what the device reads of it: protocol, type 0, request 0, then zeros');
  assert.deepEqual(tooLong.slice(0, 3), [2, 0, 0]);
  assert.ok(tooLong.slice(3).every((v) => v === 0));
  b.ws.close();
});

test('Vite serves web/ but not the files of DENIED_FILES, nor anything outside', async () => {
  const folder = mkdtempSync(join(tmpdir(), 'zs-vite-test-'));
  const web = join(folder, 'web');
  mkdirSync(join(web, '.state'), { recursive: true });
  writeFileSync(join(folder, 'outside.txt'), 'SECRET-OUTSIDE');
  writeFileSync(join(web, 'page.js'), 'export const ok = 1;');
  writeFileSync(join(web, '.state', 'api_key'), 'SECRET-KEY');
  writeFileSync(join(web, '.env'), 'SECRET-ENV');
  writeFileSync(join(web, 'notes.local.md'), 'SECRET-NOTES');
  const vite = await createViteServer({ root: web, configFile: false, logLevel: 'silent', appType: 'custom',
                                        server: { middlewareMode: true, hmr: false, fs: { allow: [web], deny: DENIED_FILES } } });
  const http = createServer((req, res) => vite.middlewares(req, res, () => res.writeHead(404).end()));
  await new Promise((resolve) => http.listen(0, '127.0.0.1', () => resolve(null)));
  const at = `http://127.0.0.1:${(http.address() as AddressInfo).port}`;
  try {
    assert.equal((await fetch(`${at}/page.js`)).status, 200);
    for (const path of [`/@fs${folder}/outside.txt`, '/.state/api_key', `/@fs${web}/.state/api_key`, '/.env',
                        `/@fs${web}/.env`, '/notes.local.md', '/.state/api_key?raw', '/.env?import']) {
      const answer = await fetch(`${at}${path}`);
      assert.notEqual(answer.status, 200, path);
      assert.doesNotMatch(await answer.text(), /SECRET/, path);
    }
  } finally {
    await new Promise((resolve) => http.close(resolve));
    await vite.close();
    rmSync(folder, { recursive: true, force: true });
  }
});
