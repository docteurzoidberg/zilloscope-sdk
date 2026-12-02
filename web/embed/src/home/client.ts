/* The home feature of the web channel (components/zilloscope_web/home_feature.h): what the display is (INFO), what it
   shows (STATE, sent at each change), and the commands of the home tab: the services Home Assistant calls, power,
   brightness. Over the HTTP fallback, the device sends nothing by itself: the state is asked for every 2 s. */
import type { Channel } from '../channel';

export const HomeType = { REQUEST: 24, INFO: 25, STATE: 26, CALL: 27, POWER: 28, BRIGHTNESS: 29 } as const;

export interface HomeMode {
  name: string;
  type: string;  // clock, weather, effects, paint...
}

export interface HomeInfo {
  project: string;
  modes: HomeMode[];
  effects: string[];
  notification_types: { name: string; value: number }[];
  mirror: boolean;
}

export interface HomeState {
  display: string;  // the encoded display state (controller.h), for the mirror
  text: string;  // the notification shown
  on: boolean;
  brightness: number;  // %
  mode: string;
  effect: string;  // "none" outside the effects mode
  inputs: Record<string, string>;  // the Home Assistant values the modes read
}

const POLL_MS = 2000;
const encoder = new TextEncoder();
const decoder = new TextDecoder();

/* A CALL payload: the service's name (length u8), its argument count (u8), then each argument's name (length u8)
   and value as text (length u16) */
export function encodeCall(service: string, args: Record<string, string | number> = {}): Uint8Array {
  const parts: number[] = [];
  const text = (value: string, long: boolean) => {
    const bytes = encoder.encode(value);
    if (long) parts.push(bytes.length & 0xff, bytes.length >> 8);
    else parts.push(bytes.length);
    parts.push(...bytes);
  };
  text(service, false);
  const entries = Object.entries(args);
  parts.push(entries.length);
  for (const [name, value] of entries) {
    text(name, false);
    text(String(value), true);
  }
  return Uint8Array.from(parts);
}

export class HomeClient {
  info: HomeInfo | null = null;
  state: HomeState | null = null;
  private listeners = new Set<() => void>();
  /* When the state came (the mirror measures how late it is) */
  receivedAt = 0;

  constructor(private readonly channel: Channel) {
    channel.on(HomeType.INFO, (payload) => {
      this.info = JSON.parse(decoder.decode(payload)) as HomeInfo;
      this.changed();
    });
    channel.on(HomeType.STATE, (payload) => {
      this.state = JSON.parse(decoder.decode(payload)) as HomeState;
      this.receivedAt = Date.now();
      this.changed();
    });
    channel.onConnect(() => this.request());
    setInterval(() => { if (channel.state === 'http') this.request(); }, POLL_MS);
  }

  onChange(listener: () => void): () => void {
    this.listeners.add(listener);
    return () => this.listeners.delete(listener);
  }

  request(): void {
    this.channel.send(HomeType.REQUEST);
  }

  call(service: string, args: Record<string, string | number> = {}): void {
    this.channel.send(HomeType.CALL, encodeCall(service, args));
  }

  power(on: boolean): void {
    this.channel.send(HomeType.POWER, Uint8Array.of(on ? 1 : 0));
  }

  brightness(percent: number): void {
    this.channel.send(HomeType.BRIGHTNESS, Uint8Array.of(Math.max(0, Math.min(100, Math.round(percent)))));
  }

  private changed(): void {
    for (const listener of this.listeners) listener();
  }
}
