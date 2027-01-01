/* The display's packs of assets, for the mirrors that have not their bytes (common/assets.ts): served as the device
   does, on its own page's port (web.ts) and on the simulator's (main.ts). */
import type { IncomingMessage, ServerResponse } from 'node:http';

import type { Firmware } from './firmware.js';

const ASSETS_PATH = '/zilloscope/assets/';  // beside the mirror module, as the mirrors look for them (assetsFolder)

/* Answers a request for a pack; false: another request */
export function serveAsset(req: IncomingMessage, res: ServerResponse, firmware: Firmware): boolean {
  const path = (req.url ?? '').split('?')[0];
  if (!path.startsWith(ASSETS_PATH)) return false;
  const bytes = firmware.asset(path.slice(ASSETS_PATH.length));
  if (!bytes) {
    res.writeHead(404, { 'content-type': 'text/plain' }).end('not found');
    return true;
  }
  res.writeHead(200, { 'content-type': 'application/octet-stream', 'content-length': bytes.length,
                       'cache-control': 'max-age=31536000, immutable' }).end(bytes);
  return true;
}
