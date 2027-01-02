/* A file sent to the simulated display's memory card, a little at each step, for the replays and the recordings: the same
   calls as a client's (common/card-files.ts), in virtual time. */
import { encodeCall, type CardCall } from '../../common/card-files.js';
import { FileOp, MAX_SLICE } from '../../common/protocol.js';
import type { Firmware } from '../server/firmware.js';

const TOKEN = 1;

export class CardSender {
  private sent = 0;

  /* `bytes`: a real file's; else zeros, `size` of them */
  constructor(private readonly fw: Firmware, private readonly path: string, private readonly size: number,
              private readonly bytes: Uint8Array = new Uint8Array(size)) {
    this.call({ op: FileOp.BEGIN });
  }

  /* Sends what is missing up to `share` (0 to 1) of the file; the whole of it ends it */
  to(share: number): void {
    const until = Math.min(this.size, Math.floor(this.size * share));
    if (this.sent >= this.size) return;
    while (this.sent < until) {
      const length = Math.min(MAX_SLICE, until - this.sent);
      this.call({ op: FileOp.WRITE, offset: this.sent, length }, this.bytes.subarray(this.sent, this.sent + length));
      this.sent += length;
    }
    if (this.sent === this.size) this.call({ op: FileOp.END });
  }

  cancel(): void {
    this.call({ op: FileOp.CANCEL });
  }

  private call(call: CardCall, data?: Uint8Array): void {
    const answer = this.fw.route('files', encodeCall({ path: this.path, token: TOKEN, size: this.size, replace: true, ...call }, data));
    if (answer?.status !== 200)
      throw new Error(`${this.path}: ${answer ? new TextDecoder().decode(answer.body) : 'the display takes no file'}`);
  }
}
