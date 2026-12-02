/* The home feature of the web channel (components/zilloscope_web/home_feature.h): what the display is (INFO), what it
   shows (STATE, sent at each change), and the commands of the home tab: the services Home Assistant calls, power,
   brightness. Over the HTTP fallback, the device sends nothing by itself: the state is asked for every 2 s. */
import { HomeType } from '../../../common/protocol';
import type { Channel } from '../channel';

export { HomeType };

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

const isObject = (v: unknown): v is Record<string, unknown> => !!v && typeof v === 'object' && !Array.isArray(v);
const isStrings = (v: unknown): v is string[] => Array.isArray(v) && v.every((s) => typeof s === 'string');
function json(text: string): unknown {
  try {
    return JSON.parse(text);
  } catch {
    return undefined;
  }
}

/* INFO as the page uses it, or undefined: a field missing or of another type (another version of the device) */
export function parseInfo(text: string): HomeInfo | undefined {
  const v = json(text);
  if (!isObject(v) || typeof v.project !== 'string' || !isStrings(v.effects) || typeof v.mirror !== 'boolean') return undefined;
  if (!Array.isArray(v.modes) || !v.modes.every((m) => isObject(m) && typeof m.name === 'string')) return undefined;
  if (!Array.isArray(v.notification_types) || !v.notification_types.every((n) => isObject(n) &&
      typeof n.name === 'string' && typeof n.value === 'number')) return undefined;
  return v as unknown as HomeInfo;
}

/* STATE as the page uses it, or undefined */
export function parseState(text: string): HomeState | undefined {
  const v = json(text);
  if (!isObject(v) || typeof v.display !== 'string' || typeof v.text !== 'string' || typeof v.on !== 'boolean' ||
      typeof v.brightness !== 'number' || typeof v.mode !== 'string' || typeof v.effect !== 'string' ||
      !isObject(v.inputs) || !Object.values(v.inputs).every((s) => typeof s === 'string')) return undefined;
  return v as unknown as HomeState;
}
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
      const info = parseInfo(decoder.decode(payload));
      if (!info) return console.warn('zilloscope: an INFO this page cannot read');
      this.info = info;
      this.changed();
    });
    channel.on(HomeType.STATE, (payload) => {
      const state = parseState(decoder.decode(payload));
      if (!state) return console.warn('zilloscope: a STATE this page cannot read');
      this.state = state;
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
