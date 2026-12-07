/* The setup feature of the web channel (components/zilloscope_web/setup_feature.h): the extensions' setup assistants
   (components/zilloscope/setup.h), described as data (PROCEDURE, one per procedure) and led from the Setup tab
   (BEGIN, COMMAND, NEXT, CANCEL, RESET), their state (STATE) sent at each change, live values included. Over the HTTP
   fallback, the device sends nothing by itself: the state is asked for every second while a session runs. */
import { SetupType } from '../../../common/protocol';
import type { Channel } from '../channel';

export { SetupType };

export interface SetupValue { key: string; label: string; unit: string }
export type SetupControl =
  | { kind: 'button'; key: string; label: string }
  | { kind: 'slider'; key: string; label: string; min: number; max: number; step: number };
export interface SetupStep { instruction: string; values: SetupValue[]; controls: SetupControl[] }
export interface SetupProcedure {
  extension: string;
  title: string;
  version: number;
  results: string[];
  steps: SetupStep[];
}
export interface SetupState {
  extension: string;  // the session's, "" without one
  step: number;
  ready: boolean;  // the step's condition is met: NEXT is taken
  live: Record<string, string>;
  states: Record<string, string>;  // by extension: "set 2026-12-07", "from YAML" or "not set"
  defaults: Record<string, Record<string, string>>;  // by extension: the result in use
}

const POLL_MS = 1000;

const isObject = (v: unknown): v is Record<string, unknown> => !!v && typeof v === 'object' && !Array.isArray(v);
const isText = (v: unknown): v is string => typeof v === 'string';
const isTexts = (v: unknown): v is Record<string, string> => isObject(v) && Object.values(v).every(isText);
function json(text: string): unknown {
  try {
    return JSON.parse(text);
  } catch {
    return undefined;
  }
}

function isControl(c: unknown): c is SetupControl {
  if (!isObject(c) || !isText(c.key) || !isText(c.label)) return false;
  if (c.kind === 'button') return true;
  return c.kind === 'slider' && typeof c.min === 'number' && typeof c.max === 'number' && typeof c.step === 'number';
}

/* PROCEDURE as the page uses it, or undefined: a field missing or of another type (another version of the device) */
export function parseProcedure(text: string): SetupProcedure | undefined {
  const v = json(text);
  if (!isObject(v) || !isText(v.extension) || !isText(v.title) || typeof v.version !== 'number' ||
      !Array.isArray(v.results) || !v.results.every(isText) || !Array.isArray(v.steps) || !v.steps.length) return undefined;
  const stepsOk = v.steps.every((s) => isObject(s) && isText(s.instruction) && Array.isArray(s.values) &&
    s.values.every((x) => isObject(x) && isText(x.key) && isText(x.label) && isText(x.unit)) &&
    Array.isArray(s.controls) && s.controls.every(isControl));
  return stepsOk ? v as unknown as SetupProcedure : undefined;
}

/* STATE as the page uses it, or undefined */
export function parseSetupState(text: string): SetupState | undefined {
  const v = json(text);
  if (!isObject(v) || !isText(v.extension) || typeof v.step !== 'number' || typeof v.ready !== 'boolean' ||
      !isTexts(v.live) || !isTexts(v.states) || !isObject(v.defaults) ||
      !Object.values(v.defaults).every(isTexts)) return undefined;
  return v as unknown as SetupState;
}

const encoder = new TextEncoder();
const decoder = new TextDecoder();

/* A text on a byte's length (BEGIN and RESET's extension, COMMAND's key) */
export function encodeText(text: string): Uint8Array {
  const bytes = encoder.encode(text);
  return Uint8Array.of(bytes.length, ...bytes);
}

/* COMMAND's payload: the control's key (length u8), then its value (length u16) */
export function encodeCommand(key: string, value: string): Uint8Array {
  const v = encoder.encode(value);
  return Uint8Array.of(...encodeText(key), v.length & 0xff, v.length >> 8, ...v);
}

/* The result in use as a binding's calibration: line of the hardware YAML (capability.py): numbers bare, the rest
   quoted */
export function calibrationLine(values: Record<string, string>): string {
  const entries = Object.entries(values);
  if (!entries.length) return '';
  const value = (v: string) => /^-?\d+(\.\d+)?(e-?\d+)?$/.test(v) || v === 'true' || v === 'false' ? v : JSON.stringify(v);
  return `calibration: { ${entries.map(([k, v]) => `${k}: ${value(v)}`).join(', ')} }`;
}

export class SetupClient {
  procedures: SetupProcedure[] = [];
  state: SetupState | null = null;
  private listeners = new Set<() => void>();

  constructor(private readonly channel: Channel) {
    channel.on(SetupType.PROCEDURE, (payload) => {
      const procedure = parseProcedure(decoder.decode(payload));
      if (!procedure) return console.warn('zilloscope: a PROCEDURE this page cannot read');
      this.procedures = [...this.procedures.filter((p) => p.extension !== procedure.extension), procedure];
      this.changed();
    });
    channel.on(SetupType.STATE, (payload) => {
      const state = parseSetupState(decoder.decode(payload));
      if (!state) return console.warn('zilloscope: a setup STATE this page cannot read');
      this.state = state;
      this.changed();
    });
    channel.onConnect(() => this.request());
    setInterval(() => { if (channel.state === 'http' && this.state?.extension) this.request(); }, POLL_MS);
  }

  onChange(listener: () => void): () => void {
    this.listeners.add(listener);
    return () => this.listeners.delete(listener);
  }

  /* The procedure of the running session, or of an extension */
  procedure(extension = this.state?.extension ?? ''): SetupProcedure | undefined {
    return this.procedures.find((p) => p.extension === extension);
  }

  request(): void {
    this.procedures = [];
    this.channel.send(SetupType.REQUEST);
  }
  begin(extension: string): void { this.channel.send(SetupType.BEGIN, encodeText(extension)); }
  command(key: string, value: string): void { this.channel.send(SetupType.COMMAND, encodeCommand(key, value)); }
  next(): void { this.channel.send(SetupType.NEXT); }
  cancel(): void { this.channel.send(SetupType.CANCEL); }
  reset(extension: string): void { this.channel.send(SetupType.RESET, encodeText(extension)); }

  private changed(): void {
    for (const listener of this.listeners) listener();
  }
}
