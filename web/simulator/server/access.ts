/* What the simulator lets the network reach. Its Vite servers (its page, the display's page from its sources) serve
   files under web/, and the sources of the tabs' views (web/ of their components), but DENIED_FILES. And which browser
   pages may open the simulator's WebSocket /ws. A WebSocket is not bound by CORS: any page open in a browser of the PC or
   of the network could drive the simulator through it, so its Origin header is checked.
   Let in:
   - no Origin: a client that is not a browser page (tools/simulator.py, web/simulator/tools/stream.ts);
   - the simulator's own page: the Origin is the address the request came to (Host), by an IP address, localhost,
     a .local name or this machine's name (a name of another domain may be a DNS rebinding: refused);
   - the origins listed (Home Assistant's, whose card has the test bench). */
import { hostname } from 'node:os';
import { isIP } from 'node:net';

/* Never served: the simulators' state (the encryption key Home Assistant set, web/simulator/.state/), local notes,
   and Vite's own defaults (.env, certificates, .git), which a list of its own replaces */
export const DENIED_FILES = ['.env', '.env.*', '*.{crt,pem}', '**/.git/**', '**/.state/**', '*.local.md'];

function ownName(host: string): boolean {
  const name = host.replace(/^\[|\]$/g, '').toLowerCase();
  return isIP(name) !== 0 || name === 'localhost' || name.endsWith('.local') || name === hostname().toLowerCase();
}

/* listed: origins as "scheme://host[:port]"; blanks and unreadable ones are ignored */
export function originCheck(listed: string[]): (origin: string | undefined, host: string | undefined) => boolean {
  const origins = new Set<string>();
  for (const entry of listed) {
    try {
      if (entry.trim()) origins.add(new URL(entry.trim()).origin);
    } catch { /* not an origin */ }
  }
  return (origin, host) => {
    if (origin === undefined) return true;
    let url: URL;
    try {
      url = new URL(origin);
    } catch {
      return false;
    }
    if (origins.has(url.origin)) return true;
    return (url.protocol === 'http:' || url.protocol === 'https:') && url.host === host && ownName(url.hostname);
  };
}
