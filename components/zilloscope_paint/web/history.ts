/* Undo and redo of this browser's gestures: what a gesture changed is kept (the pixels, their colours before and
   after). Undoing sets back only those pixels, and only those that still have the gesture's colour: what another
   browser drew meanwhile stays, over the gesture too. Redo likewise. */
import type { Rgb } from 'zilloscope/common/paint';

interface Change {
  indexes: number[];
  before: Uint8Array;
  after: Uint8Array;
}

export class History {
  private undos: Change[] = [];
  private redos: Change[] = [];

  constructor(private readonly depth = 30) {}

  get canUndo(): boolean {
    return this.undos.length > 0;
  }
  get canRedo(): boolean {
    return this.redos.length > 0;
  }

  /* A gesture done: the drawing (RGB) before it and after it */
  record(before: Uint8Array, after: Uint8Array): void {
    const indexes: number[] = [];
    for (let i = 0; i < after.length; i += 3)
      if (after[i] !== before[i] || after[i + 1] !== before[i + 1] || after[i + 2] !== before[i + 2]) indexes.push(i / 3);
    if (indexes.length === 0) return;
    const pick = (data: Uint8Array) => {
      const out = new Uint8Array(indexes.length * 3);
      indexes.forEach((index, k) => out.set(data.subarray(index * 3, index * 3 + 3), k * 3));
      return out;
    };
    this.undos.push({ indexes, before: pick(before), after: pick(after) });
    if (this.undos.length > this.depth) this.undos.shift();
    this.redos = [];
  }

  /* The pixels to set to undo the last gesture, given the drawing now (null: nothing to undo) */
  undo(now: Uint8Array): Map<number, Rgb> | null {
    const change = this.undos.pop();
    if (!change) return null;
    this.redos.push(change);
    return pixels(change, now, change.after, change.before);
  }

  redo(now: Uint8Array): Map<number, Rgb> | null {
    const change = this.redos.pop();
    if (!change) return null;
    this.undos.push(change);
    return pixels(change, now, change.before, change.after);
  }
}

/* The gesture's pixels still `from`, set to `to` */
function pixels(change: Change, now: Uint8Array, from: Uint8Array, to: Uint8Array): Map<number, Rgb> {
  const out = new Map<number, Rgb>();
  change.indexes.forEach((index, k) => {
    const i = index * 3, j = k * 3;
    if (now[i] === from[j] && now[i + 1] === from[j + 1] && now[i + 2] === from[j + 2]) out.set(index, [to[j], to[j + 1], to[j + 2]]);
  });
  return out;
}
