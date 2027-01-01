/* The client of the memory card's files (components/zilloscope_sd/card_http.h): one address of the display's page, a call
   a request. For the page's file explorer, the tools and the simulator's tests. Files go by slices, each with its
   position: progress, cancel, and a cut that costs one slice. */
import { FileOp, MAX_SLICE } from './protocol.js';

export const CARD_FILES_URL = '/zilloscope/files';
export const MAX_FILE = 0x7fffffff;  // kMaxCardFile

export interface CardEntry {
  name: string;
  folder: boolean;
  size: number;
  modified: number;  // seconds since 1970
}
/* A pack of assets the display expects on its card (`assets: sd`); there: a file of its name and size */
export interface CardPack {
  name: string;
  digest: string;
  size: number;
  path: string;
  there: boolean;
}
export interface CardJob {
  kind: 'count' | 'remove' | 'check';
  path: string;
  running: boolean;
  result: string;
  files: number;
  folders: number;
  bytes: number;
}

/* A call the display refused: `result` says why (card_result_name: "not_found", "exists", "no_room"...) */
export class CardError extends Error {
  constructor(readonly result: string, readonly status: number) {
    super(`the memory card: ${result}`);
  }
}

export interface CardCall {
  op: number;
  path?: string;
  to?: string;
  token?: number;
  size?: number;
  offset?: number;
  length?: number;
  replace?: boolean;
}

/* A call's body (card_http.h): its fields, then a slice's bytes */
export function encodeCall(call: CardCall, data: Uint8Array = new Uint8Array(0)): Uint8Array<ArrayBuffer> {
  const texts = [call.path ?? '', call.to ?? ''].map((text) => new TextEncoder().encode(text));
  const out = new Uint8Array(18 + texts.reduce((sum, text) => sum + 2 + text.length, 0) + data.length);
  const view = new DataView(out.buffer);
  out[0] = call.op;
  out[1] = call.replace ? 1 : 0;
  view.setUint32(2, call.token ?? 0, true);
  view.setUint32(6, call.size ?? 0, true);
  view.setUint32(10, call.offset ?? 0, true);
  view.setUint32(14, call.length ?? 0, true);
  let at = 18;
  for (const text of texts) {
    view.setUint16(at, text.length, true);
    out.set(text, at + 2);
    at += 2 + text.length;
  }
  out.set(data, at);
  return out;
}

/* The same file sent again goes on from where it was cut: its name, size and date make its token */
export function uploadToken(name: string, size: number, modified: number): number {
  let hash = 0x811c9dc5;
  for (const byte of new TextEncoder().encode(`${name}\n${size}\n${modified}`))
    hash = Math.imul(hash ^ byte, 0x01000193) >>> 0;
  return hash;
}

export interface Transfer {
  progress?: (done: number, total: number) => void;
  signal?: AbortSignal;
}

export class CardFiles {
  /* `base`: the page's address ("http://megazillo.local"), none for the page itself */
  constructor(private readonly base = '', private readonly slice = MAX_SLICE) {}

  private async send(call: CardCall, data?: Uint8Array, signal?: AbortSignal): Promise<Response> {
    const answer = await fetch(this.base + CARD_FILES_URL, {
      method: 'POST', body: encodeCall(call, data), headers: { 'content-type': 'application/octet-stream' }, signal,
    });
    if (answer.ok) return answer;
    const result = await answer.json().then((json: { result?: string }) => json.result, () => undefined);
    throw new CardError(result ?? 'refused', answer.status);
  }
  private async ask<T>(call: CardCall, data?: Uint8Array, signal?: AbortSignal): Promise<T> {
    return await (await this.send(call, data, signal)).json() as T;
  }

  /* `free`: the card's free bytes */
  async info(path: string): Promise<Omit<CardEntry, 'name'> & { free: number }> {
    const { folder = false, size = 0, modified, free } = await this.ask<CardEntry & { free: number }>({ op: FileOp.INFO, path });
    return { folder, size, modified, free };
  }

  async list(path: string): Promise<CardEntry[]> {
    const all: CardEntry[] = [];
    for (let more = true; more;) {
      const page = await this.ask<{ entries: Partial<CardEntry>[]; more: boolean }>({ op: FileOp.LIST, path, offset: all.length });
      for (const { name = '', folder = false, size = 0, modified = 0 } of page.entries) all.push({ name, folder, size, modified });
      more = page.more && page.entries.length > 0;
    }
    return all;
  }

  makeFolder(path: string): Promise<unknown> { return this.ask({ op: FileOp.FOLDER, path }); }
  move(path: string, to: string): Promise<unknown> { return this.ask({ op: FileOp.MOVE, path, to }); }

  async read(path: string, offset: number, length: number, signal?: AbortSignal): Promise<Uint8Array<ArrayBuffer>> {
    return new Uint8Array(await (await this.send({ op: FileOp.READ, path, offset, length }, undefined, signal)).arrayBuffer());
  }

  /* A whole file, `size` as the list gave it */
  async download(path: string, size: number, { progress, signal }: Transfer = {}): Promise<Uint8Array<ArrayBuffer>[]> {
    const slices: Uint8Array<ArrayBuffer>[] = [];
    for (let done = 0; done < size;) {
      const length = Math.min(this.slice, size - done);
      const bytes = await this.read(path, done, length, signal);
      if (bytes.length !== length) throw new CardError('changed', 200);  // shorter than it was
      slices.push(bytes);
      done += length;
      progress?.(done, size);
    }
    return slices;
  }

  /* Sends a file to `path`; aborted, what was sent stays on the card for another time, unless cancelUpload() */
  async upload(path: string, file: Blob, token: number, replace = false, { progress, signal }: Transfer = {}): Promise<void> {
    if (file.size > MAX_FILE) throw new CardError('too_large', 0);
    const call = { path, token, size: file.size, replace };
    let { offset } = await this.ask<{ offset: number }>({ op: FileOp.BEGIN, ...call }, undefined, signal);
    progress?.(offset, file.size);
    while (offset < file.size) {
      const data = new Uint8Array(await file.slice(offset, offset + this.slice).arrayBuffer());
      ({ offset } = await this.ask<{ offset: number }>({ op: FileOp.WRITE, ...call, offset }, data, signal));
      progress?.(offset, file.size);
    }
    await this.job({ op: FileOp.END, ...call });  // a pack of assets is read back before it is in its place
  }
  cancelUpload(path: string, size: number, token: number): Promise<unknown> {
    return this.ask({ op: FileOp.CANCEL, path, size, token });
  }

  private async job(call: CardCall, each?: (job: CardJob) => void): Promise<CardJob> {
    let { job } = await this.ask<{ job?: CardJob }>(call);
    while (job?.running) {
      each?.(job);
      await new Promise((resolve) => setTimeout(resolve, 200));
      ({ job } = await this.ask<{ job?: CardJob }>({ op: FileOp.JOB }));
    }
    if (job && job.result !== 'ok') throw new CardError(job.result, 200);
    return job as CardJob;
  }
  /* What a file or a folder has; a folder is counted or removed by the display, which tells how it goes */
  count(path: string, each?: (job: CardJob) => void): Promise<CardJob> { return this.job({ op: FileOp.COUNT, path }, each); }
  remove(path: string, each?: (job: CardJob) => void): Promise<CardJob> { return this.job({ op: FileOp.REMOVE, path }, each); }
  /* The packs of assets the display expects, and the files among them it no longer does: to remove(), if wanted */
  packs(): Promise<{ packs: CardPack[]; others: { path: string; size: number }[] }> { return this.ask({ op: FileOp.PACKS }); }
  sendPack(pack: CardPack, bytes: Blob, transfer?: Transfer): Promise<void> {
    return this.upload(pack.path, bytes, Number.parseInt(pack.digest, 16), true, transfer);
  }
  /* Reads a pack that is there: refused as "damaged" if it is not the one expected */
  check(path: string, each?: (job: CardJob) => void): Promise<CardJob> { return this.job({ op: FileOp.CHECK, path }, each); }
  stop(): Promise<unknown> { return this.ask({ op: FileOp.STOP }); }
}
