/* The display's own web page (zilloscope_web), served as the device serves it: the page at /, /zilloscope/info, the
   HTTP fallback (POST /zilloscope/message) and the web channel's WebSocket at /ws, all on one port (the device uses
   80 and 81). The messages go through the simulated device's web channel (sim.cpp, zs_web), so the page draws on
   the simulator as on the display; the home feature adds itself, and the mirror module is served at
   /zilloscope/mirror.js (as a device with mirror: true), the packs of assets under /zilloscope/assets/ (assets.ts),
   what the extensions answer at /zilloscope/<name> (the memory card's files). ESPHome's own interface is not simulated
   (esphome_ui false).
   The page comes from its sources through Vite (web/embed, reloaded as they change); ZS_WEB_PAGE=built serves the
   built one instead, as the firmware embeds it: with the modules of its tabs' views inside, as the last build of the
   simulator made it (npm run embed, then simulator.py <project> build). */
import { existsSync, readFileSync } from 'node:fs';
import { createServer, type IncomingMessage, type Server, type ServerResponse } from 'node:http';
import { dirname, join } from 'node:path';

import { createServer as createViteServer, type ViteDevServer } from 'vite';
import { WebSocket, WebSocketServer } from 'ws';

import { sourceOf } from '../../embed/modules.js';
import { Client, MAX_MESSAGE } from '../../common/protocol.js';
import { originCheck } from './access.js';
import { serveAsset } from './assets.js';
import type { Firmware, WebMessage } from './firmware.js';
import { ROOT } from './project.js';

const PAGE = join(ROOT, 'components/zilloscope_web/page.html');
const SOURCES = join(ROOT, 'web/embed');
const FROM_SOURCES = process.env.ZS_WEB_PAGE !== 'built';
const HTTP_CLIENT = Client.HTTP;  // the fallback's client
const BROADCAST = Client.BROADCAST;
const MAX_ROUTE_BODY = 1 << 20;  // the simulator holds a route's body whole; the device gives it as it comes

export interface WebOptions {
  port: number;
  name: string;
  width: number;
  height: number;
  features: string[];
  /* The display's mirror module, served at /zilloscope/mirror.js for the home tab (the device's mirror: true) */
  mirror: string;
  /* The add-on's gallery of the display (zilloscope_web gallery), told to the page; empty: none */
  gallery: string;
  /* The built page with those modules inside (tools/gen_config.py); by default the page alone */
  page?: string;
  /* The modules of its tabs' views, by the tab's name: the file, from the repository (config.json) */
  modules?: Record<string, string>;
  log: (line: string) => void;
  /* Whether a page of that origin may reach the extensions' routes (access.ts); by default only the page itself */
  allowed?: (origin: string | undefined, host: string | undefined) => boolean;
}

/* A body the device's server would hand over: with a content type that is not a form's */
function rawBody(req: IncomingMessage): boolean {
  const type = req.headers['content-type'] ?? '';
  return type !== '' && !type.startsWith('application/x-www-form-urlencoded') && !type.startsWith('multipart/');
}

export function startWeb(options: WebOptions, firmware: () => Firmware): Server {
  const clients = new Map<number, WebSocket>();
  let nextClient = 1;

  /* What the channel sent: to the WebSocket clients; the HTTP fallback's answers, framed as on the device
     (protocol.h, web_http_frame: length u16, then the message) */
  function deliver(out: WebMessage[]): Uint8Array {
    const replies: number[] = [];
    for (const message of out) {
      if (message.to === HTTP_CLIENT) {
        replies.push(message.data.length & 0xff, message.data.length >> 8, ...message.data);
      } else if (message.to === BROADCAST) {
        for (const [id, ws] of clients)
          if (id !== message.except && ws.readyState === WebSocket.OPEN) ws.send(message.data);
      } else {
        const ws = clients.get(message.to);
        if (ws?.readyState === WebSocket.OPEN) ws.send(message.data);
      }
    }
    return Uint8Array.from(replies);
  }

  let vite: ViteDevServer | null = null;
  async function sendPage(res: ServerResponse): Promise<void> {
    // Read each time: an edited page shows at the next reload
    const page = vite ? await vite.transformIndexHtml('/', readFileSync(join(SOURCES, 'page.html'), 'utf8')) : readFileSync(options.page ?? PAGE);
    res.writeHead(200, { 'content-type': 'text/html', 'cache-control': 'no-cache' });
    res.end(page);
  }
  function notFound(res: ServerResponse): void {
    res.writeHead(404, { 'content-type': 'text/plain' }).end('not found');
  }

  /* What the extensions answer (components/zilloscope/web_route.h), POST /zilloscope/<name>. ESPHome's server refuses
     the pages of other sites before it reads a body: here too, for every route */
  const allowed = options.allowed ?? originCheck([]);
  function serveRoute(name: string, req: IncomingMessage, res: ServerResponse): void {
    const refuse = (status: number, text: string) => {
      res.writeHead(status, { 'content-type': 'text/plain' }).end(text);
      req.resume();
    };
    if (!allowed(req.headers.origin, req.headers.host)) return refuse(403, '');
    if (!rawBody(req)) return refuse(400, 'bad body');
    const chunks: Buffer[] = [];
    let size = 0;
    req.on('data', (chunk: Buffer) => { size += chunk.length; if (size <= MAX_ROUTE_BODY) chunks.push(chunk); });
    req.on('end', () => {
      if (size > MAX_ROUTE_BODY) return void res.writeHead(413, { 'content-type': 'text/plain' }).end('bad body');
      const answer = firmware().route(name, new Uint8Array(Buffer.concat(chunks)));
      if (!answer) return notFound(res);
      res.writeHead(answer.status, { 'content-type': answer.type, 'cache-control': 'no-store' }).end(answer.body);
    });
  }

  const server = createServer((req: IncomingMessage, res: ServerResponse) => {
    const path = (req.url ?? '/').split('?')[0];
    const route = /^\/zilloscope\/(\w+)$/.exec(path)?.[1];
    const tab = /^\/zilloscope\/tabs\/(\w+)\.js$/.exec(path)?.[1];
    if (path === '/' && req.method === 'GET') {
      sendPage(res).catch((e) => res.writeHead(500, { 'content-type': 'text/plain' }).end(String(e)));
    } else if (path === '/favicon.ico') {
      res.writeHead(204).end();
    } else if (path === '/zilloscope/info') {
      res.writeHead(200, { 'content-type': 'application/json', 'cache-control': 'no-store' });
      res.end(firmware().webInfo(options.name, options.port, options.gallery));
    } else if (tab && options.modules?.[tab]) {
      // A tab's view, a module of its component: from its source, beside it (web/embed/modules.ts)
      const file = join(ROOT, options.modules[tab]), source = sourceOf(file);
      res.writeHead(200, { 'content-type': 'text/javascript', 'cache-control': 'no-cache' })
        .end(vite && existsSync(source) ? `import '/@fs${source}';` : readFileSync(file));
    } else if (path === '/zilloscope/mirror.js') {
      try {
        const module = readFileSync(options.mirror);
        res.writeHead(200, { 'content-type': 'text/javascript', 'cache-control': 'no-cache' }).end(module);
      } catch {
        notFound(res);
      }
    } else if (serveAsset(req, res, firmware())) {
      // sent
    } else if (path === '/zilloscope/message' && req.method === 'POST') {
      // As the device's server: no body read without a content type, nor from a form
      if (!rawBody(req)) {
        res.writeHead(400, { 'content-type': 'text/plain' }).end('bad body');
        req.resume();
        return;
      }
      const chunks: Buffer[] = [];
      let size = 0;
      req.on('data', (chunk: Buffer) => { size += chunk.length; if (size <= MAX_MESSAGE) chunks.push(chunk); });
      req.on('end', () => {
        if (size === 0 || size > MAX_MESSAGE) {
          res.writeHead(size ? 413 : 400, { 'content-type': 'text/plain' }).end('bad body');
          return;
        }
        const replies = deliver(firmware().web(HTTP_CLIENT, new Uint8Array(Buffer.concat(chunks))));
        res.writeHead(200, { 'content-type': 'application/octet-stream' }).end(replies);
      });
    } else if (route && req.method === 'POST') {
      serveRoute(route, req, res);
    } else if (vite) {
      vite.middlewares(req, res, () => notFound(res));  // the page's modules
    } else {
      notFound(res);
    }
  });
  if (FROM_SOURCES) {
    createViteServer({
      configFile: join(SOURCES, 'vite.config.ts'),
      // With the folders of its tabs' views: web/ of their components
      server: { middlewareMode: true, hmr: { server }, fs: { allow: Object.values(options.modules ?? {}).map((file) => dirname(sourceOf(join(ROOT, file)))) } },
      appType: 'custom',
      logLevel: 'warn',
    }).then((v) => (vite = v), (e) => options.log(`web page: Vite failed, the built page is served (${e})`));
  }

  const wss = new WebSocketServer({ noServer: true, maxPayload: 64 * 1024 });
  server.on('upgrade', (req, socket, head) => {
    if (req.url === '/ws') wss.handleUpgrade(req, socket, head, (ws) => wss.emit('connection', ws, req));
    else if (!FROM_SOURCES) socket.destroy();  // else Vite's reload channel
  });
  wss.on('connection', (ws) => {
    const id = nextClient++;
    clients.set(id, ws);
    ws.on('message', (data, binary) => {
      if (!binary) return;  // text frames are not the channel's (as on the device)
      const bytes = new Uint8Array(Array.isArray(data) ? Buffer.concat(data) : data as Buffer);
      // Over the limit: the device answers TOO_LONG without reading it (type and request 0), then closes the connection
      const message = bytes.length > MAX_MESSAGE ? Uint8Array.from([firmware().webProtocol, 0, 0, ...new Uint8Array(MAX_MESSAGE)])
        : bytes;
      deliver(firmware().web(id, message));
      if (bytes.length > MAX_MESSAGE) ws.close();
    });
    ws.on('close', () => {
      clients.delete(id);
      deliver(firmware().webClosed(id));
    });
  });

  // The states the home feature broadcasts at each step, until the server closes
  const pending = setInterval(() => deliver(firmware().webPending()), 33);
  server.on('close', () => { clearInterval(pending); wss.close(); });

  server.listen(options.port, () => options.log(`web page: http://localhost:${options.port}/ (${options.features.join(', ') || 'no feature'}; ${FROM_SOURCES ? 'from its sources' : 'built'})`));
  return server;
}
