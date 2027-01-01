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

/* Bytes at hand are given at once, without a promise: a recording in virtual time does not wait */
export type AssetFetcher = (request: AssetRequest) => Uint8Array | Promise<Uint8Array>;

/* Where the packs of a mirror module are, whoever serves it (a display, the simulator, Home Assistant): in the folder
   assets/ beside it, each under "<name>-<digest>" (asset_loader.h, asset_file_name) */
export function assetsFolder(moduleUrl: string): string {
  return `${moduleUrl.split(/[?#]/)[0].replace(/[^/]*$/, '')}assets/`;
}

/* Brings the packs from such a folder */
export function assetsFrom(folder: string): (request: AssetRequest) => Promise<Uint8Array> {
  return async ({ name, digest }) => {
    const url = `${folder}${name}-${digest}`;
    const response = await fetch(url);
    if (!response.ok) throw new Error(`HTTP ${response.status} (${url})`);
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
      const bytes = fetcher(request);
      outcome = deliverAsset(m, request, bytes instanceof Uint8Array ? bytes : await bytes);
    } catch (error) {
      m.ccall('zsm_asset_failed', null, ['string'], [request.name]);
      outcome = `failed: ${error instanceof Error ? error.message : String(error)}`;
    }
    log?.(request, outcome);
  }));
}
