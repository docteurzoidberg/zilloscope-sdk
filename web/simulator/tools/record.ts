/* Records a scenario of the display (the same WebAssembly as the simulator, project.ts) into raw RGB frames, for
   tools/make_gif.py. Runs in virtual time, so it is exact and faster than real time.
   Usage: npx tsx simulator/tools/record.ts SCENARIO OUTPUT.bin [fps]   (ZS_PROJECT=<project> if several are built)
   Scenarios: boot (splash and wait as configured, then the default mode), mode:<name> (4 s), alert, effect:<name>
   (6 s), tour (the start, then every mode and an alert). */
import { writeFileSync } from 'node:fs';

import { Firmware } from '../server/firmware.js';
import { deviceSettings, projectConfig, simulatorSettings, startInputs } from '../server/project.js';

type Step = { ms: number; run?: (fw: Firmware) => void; record?: boolean };

const config = projectConfig();
const settings = simulatorSettings();
const mode = (name: string): Step[] => [{ ms: 0, run: (fw) => fw.service('mode', { name }) }, { ms: 4000, record: true }];
const alert: Step[] = [
  { ms: 0, run: (fw) => fw.service('notify', { type: '2', content: 'DOOR OPEN' }) }, { ms: 3500, record: true },
];
const BOOT_MS = 12000;  // splash and wait, whatever the configuration (they end on their own)

/* Each scenario: steps; only recorded steps produce frames */
const SCENARIOS: Record<string, Step[]> = {
  boot: [{ ms: BOOT_MS, record: true }],
  alert: [{ ms: BOOT_MS }, ...alert],
  tour: [{ ms: BOOT_MS, record: true }, ...config.modes.flatMap(mode), ...alert],
};

const [name = 'tour', output = 'frames.bin', fpsText = '20'] = process.argv.slice(2);
if (name.startsWith('effect:')) {
  const effect = name.slice(7);
  SCENARIOS[name] = [
    { ms: BOOT_MS }, { ms: 0, run: (fw) => fw.service('start_effect', { name: effect }) }, { ms: 6000, record: true },
  ];
} else if (name.startsWith('mode:')) {
  SCENARIOS[name] = [{ ms: BOOT_MS }, ...mode(name.slice(5))];
}
const scenario = SCENARIOS[name];
if (!scenario) throw new Error(`unknown scenario ${name}: ${Object.keys(SCENARIOS).join(', ')}, mode:<name>, effect:<name>`);
const fps = Number(fpsText);
const frameMs = 1000 / fps;
const STEP_MS = 10;

const fw = await Firmware.load(deviceSettings(config, settings));
for (const [key, value] of Object.entries(startInputs(fw.describe().inputs, settings))) fw.input(key, value);
const clock = new Date(2026, 10, 25, 21, 47, 12);  // fixed, for repeatable GIFs

const frames: Uint8Array[] = [];
let now = 0;
let nextFrame = 0;
for (const step of scenario) {
  step.run?.(fw);
  const end = now + step.ms;
  while (now < end) {
    fw.setTime(new Date(clock.getTime() + now));
    fw.step(STEP_MS, clock.getTime() + now);
    now += STEP_MS;
    if (step.record && now >= nextFrame) {
      frames.push(fw.frame());
      nextFrame += frameMs;
    } else if (!step.record) {
      nextFrame = now;
    }
  }
}
const header = Buffer.alloc(12);
header.writeUInt32LE(fw.width, 0);
header.writeUInt32LE(fw.height, 4);
header.writeUInt32LE(fps, 8);
writeFileSync(output, Buffer.concat([header, ...frames.map((f) => Buffer.from(f))]));
console.log(`${output}: ${frames.length} frames ${fw.width}x${fw.height} at ${fps} fps`);
