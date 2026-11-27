/* Messages between the simulator server and the page. Frames travel as binary WebSocket messages
   (width x height x 3 bytes, RGB888); everything else is JSON text. */

import type { LedSettings } from '../../common/display.js';

export interface ServiceArgInfo {
  name: string;
  type: 'bool' | 'int' | 'float' | 'string';
}

export interface ServiceInfo {
  name: string;
  args: ServiceArgInfo[];
}

/* Test bench: the types compiled into the display's simulator, with their options (components/zilloscope/
   registry.py, catalog), and what the YAML configured. Option values travel as text, as params.h reads them. */
export interface OptionInfo {
  name: string;
  kind: 'bool' | 'int' | 'float' | 'choice' | 'color' | 'text';
  min?: number;
  max?: number;
  choices?: string[];
  default?: string;
  hint?: string;
}

export interface TypeInfo {
  options: OptionInfo[];
  slots?: string[];  // screens: the slots it can fill (empty: any)
}

export interface Catalog {
  effects: Record<string, TypeInfo>;
  screens: Record<string, TypeInfo>;
  notifications: Record<string, TypeInfo>;
  views: Record<string, Record<string, TypeInfo>>;  // by mode type
  configured: {
    screens: { slot: string; type: string; params: Record<string, string> }[];
    modes: { name: string; type: string; params: Record<string, string>;
             view: { type: string; options: Record<string, string> } | null }[];
    effects: { name: string; type: string; params: Record<string, string> }[];
  };
}

/* A definition changed by the test bench (sim/lab.h): an effect (replaced or added), a screen by its slot, a mode
   (its type and options, the view's included as params.h gets them) */
export interface LabDefinition {
  kind: 'effect' | 'screen' | 'mode';
  name: string;
  type: string;
  params: Record<string, string>;
}

export interface Description {
  services: ServiceInfo[];
  modes: string[];
  effects: string[];
  width: number;
  height: number;
  /* The display (projects/<project>) and the fingerprint of its compiled configuration (tools/gen_config.py) */
  project: string;
  fingerprint: string;
  /* Keys of the Home Assistant values the modes read ("<mode>.<field>", mode.h InputSpec) */
  inputs: string[];
  /* LED look of the page (<project>.simulator.json "led": a preset and overrides, common/display.ts) */
  led?: LedSettings;
  /* Test bench (config.json, catalog) */
  catalog?: Catalog;
}

export interface Status {
  state: string;
  mode: string;
  effect: string;
  /* What the panels get (0..255, 0 when off): the page and the cards only tell lit from dark */
  brightness: number;
  /* Home Assistant's setting (0..100 % of max_brightness) and the display power */
  brightness_percent: number;
  display_on: boolean;
  power_w: number;
  queue: number;
  fps: number;
  /* ESPHome native API: clients that said Hello, and whether Home Assistant set an encryption key */
  api_clients: number;
  api_encrypted: boolean;
  /* The device's step and the hash of its frame at that step: the page checks its mirror against them */
  step: number;
  frame_hash: number;
  /* E1.31 packets per second shown (stream mode) */
  e131_pps: number;
}

/* The device's display state and notification text, as its display_state / display_notification sensors */
export interface DisplayState {
  state: string;
  text: string;
}

export type ServerMessage =
  | { t: 'describe'; description: Description; inputs: Record<string, string>; display: DisplayState;
      lab: LabDefinition[] }
  /* A test bench definition the device applied: the mirrors apply it too */
  | { t: 'lab'; definition: LabDefinition }
  | { t: 'status'; status: Status }
  | { t: 'event'; key: string; value: string }
  | { t: 'log'; line: string };

export type PageMessage =
  | { t: 'service'; name: string; args: Record<string, string> }
  | { t: 'input'; key: string; value: string }
  | { t: 'brightness'; value: number }  // percent, as the Brightness number of Home Assistant
  | { t: 'display'; on: boolean }
  /* no_time_ms: the time withheld that long after the start (the waiting screen) */
  | { t: 'restart'; no_time_ms?: number }
  /* Test bench: apply a definition (an effect is started at once), or restart without any */
  | { t: 'lab'; definition: LabDefinition }
  | { t: 'lab_reset' }
  /* A simulated OTA: the progress over ota_ms, then a reboot (success) or, from 60 %, an error and back */
  | { t: 'ota'; outcome: 'success' | 'error' };
