/* The packs of assets a mirror module has not (components/zilloscope/asset_loader.h): an effect's pictures, asked for
   when it starts, each request once ("name\tdigest\tsize" lines, zsm_asset_requests). Whoever runs the mirror brings
   the bytes; the module checks them whole, and draws the effect from its start. */

export interface AssetRequest {
  name: string;
  digest: string;  // what the pack is, 8 hexadecimal digits: another version has another
  size: number;    // in bytes
}

/* What a page says of the pack of the effect shown (Mirror.assetState) */
export type AssetState = '' | 'loading' | 'missing';

export type AssetFetcher = (request: AssetRequest) => Promise<Uint8Array>;

/* Where a display serves its packs: "<name>-<digest>" under this path, the same on the simulator */
export const ASSETS_PATH = '/zilloscope/assets/';

/* Brings the packs from a folder of a web server, each under "<name>-<digest><suffix>" */
export function assetsFrom(folder: string, suffix = ''): AssetFetcher {
  return async ({ name, digest }) => {
    const response = await fetch(`${folder}${name}-${digest}${suffix}`);
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    return new Uint8Array(await response.arrayBuffer());
  };
}

export function parseAssetRequests(text: string | undefined): AssetRequest[] {
  return (text ?? '').split('\n').filter(Boolean).map((line) => {
    const [name, digest, size] = line.split('\t');
    return { name, digest, size: Number(size) };
  });
}

export interface AssetModule {
  HEAPU8: Uint8Array;
  _malloc(size: number): number;
  ccall(name: string, ret: string | null, types: string[], args: unknown[]): unknown;
}

/* Hands a pack to the module, which keeps the memory it is written in; "ok", or why it is refused (AssetResult) */
export function deliverAsset(m: AssetModule, request: AssetRequest, bytes: Uint8Array): string {
  const pointer = bytes.length === request.size ? m._malloc(bytes.length) : 0;
  if (!pointer) {
    m.ccall('zsm_asset_failed', null, ['string'], [request.name]);
    return bytes.length === request.size ? 'failed: out of memory' : `failed: ${bytes.length} bytes, ${request.size} expected`;
  }
  m.HEAPU8.set(bytes, pointer);  // read after _malloc: the memory may have grown
  return m.ccall('zsm_asset_bytes', 'string', ['string', 'number', 'number'],
    [request.name, pointer, bytes.length]) as string;
}

/* Serves a module's requests; `log` gets each outcome. Returns when they are all handed back. */
export async function serveAssets(m: AssetModule, fetcher: AssetFetcher | undefined,
  log?: (request: AssetRequest, outcome: string) => void): Promise<void> {
  const requests = parseAssetRequests(m.ccall('zsm_asset_requests', 'string', [], []) as string | undefined);
  await Promise.all(requests.map(async (request) => {
    let outcome: string;
    try {
      if (!fetcher) throw new Error('nowhere to ask');
      outcome = deliverAsset(m, request, await fetcher(request));
    } catch (error) {
      m.ccall('zsm_asset_failed', null, ['string'], [request.name]);
      outcome = `failed: ${error instanceof Error ? error.message : String(error)}`;
    }
    log?.(request, outcome);
  }));
}
