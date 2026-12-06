/* The messages of a display's live feature (components/zilloscope_web/live_feature.h) that a mirror arriving now
   needs to follow a live effect: the last whole snapshot (its parts) and the values sent since. The simulator's server
   keeps them for each page or card that connects, and a page for its mirror when it loads again (the add-on's relay
   does the same, addon/relay). The next snapshot replaces them, at most 10 s later. */

import { HEADER, LiveType } from './protocol.js';

/* Values kept after a snapshot: a snapshot comes every 10 s (75 messages of 4 steps), a margin beyond */
const MAX_VALUES = 120;

export class LiveCache {
  private snapshot: Uint8Array[] = [];
  private values: Uint8Array[] = [];
  private building: Uint8Array[] = [];  // the parts of the snapshot being sent

  /* A message of the feature, as the display sent it */
  add(message: Uint8Array): void {
    if (message.length < HEADER + 1) return;
    if (message[1] === LiveType.SNAPSHOT) {
      if (message.length < HEADER + 4) return;
      const index = message[HEADER + 2], count = message[HEADER + 3];
      if (index === 0) this.building = [];
      if (index !== this.building.length) {  // a part missed: wait for the next snapshot
        this.building = [];
        return;
      }
      this.building.push(message);
      if (this.building.length === count) {
        this.snapshot = this.building;
        this.values = [];
        this.building = [];
      }
    } else if (message[1] === LiveType.SENSED && this.snapshot.length > 0) {
      this.values.push(message);
      if (this.values.length > MAX_VALUES) this.values.shift();
    }
  }

  /* What to give a mirror, in order: the snapshot's parts, then the values; nothing before a whole snapshot */
  messages(): Uint8Array[] {
    return [...this.snapshot, ...this.values];
  }

  clear(): void {
    this.snapshot = [];
    this.values = [];
    this.building = [];
  }
}

/* A message of the feature in JSON (the simulator's {t: 'live'}): base64, and back */
export function liveToText(message: Uint8Array): string {
  let text = '';
  for (const byte of message) text += String.fromCharCode(byte);
  return btoa(text);
}

export function liveFromText(text: string): Uint8Array {
  const raw = atob(text);
  const out = new Uint8Array(raw.length);
  for (let i = 0; i < raw.length; i++) out[i] = raw.charCodeAt(i);
  return out;
}
