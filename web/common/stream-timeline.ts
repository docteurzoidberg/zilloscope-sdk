/* When a stream (E1.31) is live on the mirror's timeline. The mirror draws the device's past (its delay: 250 ms or
   more, more again when the browser's clock is ahead of the device's), and for the steps of a live stream it draws
   the stream_remote screen, the frames coming from outside: the place (the simulator's page, the card) draws the
   frames it receives instead. Decided by the time they arrive alone, they stopped at the stream's end while the
   mirror was still drawing its last steps, and the stream_remote screen showed that long between two streams. This
   timeline tells the place whether the step the mirror draws is a live stream's, from the display states it is given
   (each applies from its step `at`), so that the last frame stays until the mirror has passed the end.
   Not part of the display's own page (web/embed): it shows no stream frames. */
import { Field, displayFields } from './display-state.js';

const KEPT = 16;  // changes remembered: a few seconds at most separate the mirror's step from the newest state

export class StreamTimeline {
  /* The changes of "live stream", in the order of their steps */
  private changes: { at: number; live: boolean }[] = [];

  /* A display state the mirror is given */
  push(state: string | undefined): void {
    const f = displayFields(state);
    if (!f) return;
    const at = Number(f[Field.AT]) >>> 0;
    const live = f[Field.STATE] === 'main' && f[Field.MODE] === 'stream' && f[Field.LIVE] !== '0';
    const last = this.changes[this.changes.length - 1];
    if (last && last.live === live) return;
    // A state sent again after a reconnection may say an older step: the timeline restarts from it.
    if (last && ((at - last.at) | 0) < 0) this.changes = [];
    this.changes.push({ at, live });
    if (this.changes.length > KEPT) this.changes.shift();
  }

  /* A live stream at this step of the device (steps wrap at 2^32); false before the first state known */
  liveAt(step: number): boolean {
    if (step < 0) return false;
    for (let i = this.changes.length - 1; i >= 0; i--) {
      if (((step - this.changes[i].at) | 0) >= 0) return this.changes[i].live;
    }
    return false;
  }

  clear(): void {
    this.changes = [];
  }
}
