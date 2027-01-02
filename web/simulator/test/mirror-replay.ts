/* Mirror determinism test: replays the simulated device and a mirror (the page's and the Home Assistant card's
   WebAssembly) side by side in virtual time, as the simulator page sees them, and compares their frames step by
   step. The device ticks every ~33 ms with jitter, the mirror renders on ~60 Hz animation frames 250 ms in the past,
   and the display state events reach it 3 ms after the device published them. Any differing step means the mirror
   no longer computes what the device shows (time, randomness, state not published...).

   A live effect that saves its state (one that draws what the display senses) is followed from the device's live
   feature instead (components/zilloscope_web/live_feature.h): every capability present, the values moving (tilted
   to and fro, now and then a tap if the effect takes them, a sound that comes and goes), the mirror joins 12 s after
   the effect started, with what the server keeps for a page that connects (the last snapshot and the values since,
   common/live-cache.ts), then the messages as they come.
   An effect that reads a pack of assets (components/zilloscope/assets.h) is followed from its start; its mirror,
   built without the packs' bytes, gets them late, as a page that asks the display for them. With packs on the memory
   card (`assets: sd`), the card is put in just before: the device reads them, and the effect starts once it has its own;
   then again without the card (nocard:<effect>): both draw the unavailable screen.
   transfer: files sent to the memory card in the effects mode, which take the screen (components/zilloscope_sd/card_transfer.h),
   one in two cut on its way, a notification over one of them.

   Both get the Home Assistant values of the display's simulator.json (its inputs), as the server gives them.

   npm run test:mirror                     # every mode of the display, stream (no source), each live effect, each with assets, transfer: 60 s each
   npx tsx simulator/test/mirror-replay.ts 300 effects   # 300 s, one mode
   npx tsx simulator/test/mirror-replay.ts 60 live       # the live effects only
   npx tsx simulator/test/mirror-replay.ts 60 assets     # the effects that read a pack of assets only
   ZS_PROJECT=zillominee npm run test:mirror              # the display, when several are built (project.ts)

   Exit code 1 if a step differs; the first ones are listed with the box of the differing pixels. */
import { pathToFileURL } from 'node:url';

import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

import { LiveCache } from '../../common/live-cache.js';
import { Mirror } from '../../common/mirror.js';
import { Firmware } from '../server/firmware.js';
import { NO_SENSED, type Sensed } from '../shared/messages.js';
import { CardSender } from '../tools/card-sender.js';
import { deviceSettings, fillCard, GENERATED, PROJECT, projectConfig, simulatorSettings, startInputs, WEB_MODULE } from '../server/project.js';

const DELAY_MS = 250;  // the page's presentation delay
const LATENCY_MS = 3;  // device event -> page
const ASSETS_MS = 1500;  // a pack asked for -> its bytes
const REPORTED = 8;    // differing steps listed per mode

// Its storage empty, in folders of its own: the replay does not depend on the files sent to the simulator (the icons
// a display keeps, storage_icons.h, which the device would show and the mirror, below, would not get)
const SETTINGS = (() => {
  const settings = deviceSettings(projectConfig(), simulatorSettings());
  const empty = () => {
    const folder = mkdtempSync(join(tmpdir(), 'zs-replay-'));
    process.on('exit', () => rmSync(folder, { recursive: true, force: true }));
    return folder;
  };
  if (settings.web_storage_dir !== undefined) settings.web_storage_dir = empty();
  if (settings.web_sd_storage_dir !== undefined) settings.web_sd_storage_dir = empty();
  return settings;
})();

const CARD_PACKS = SETTINGS.web_sd_storage_dir !== undefined && fillCard(SETTINGS.web_sd_storage_dir);

interface Frame { hash: number; frame: Uint8Array }

interface Result { compared: number; lines: string[]; mirrored: boolean; unknown: number }

/* `mode`: a mode's name, stream, live:<effect>, assets:<effect>, nocard:<effect> or transfer */
async function replay(mode: string, durationMs: number): Promise<Result> {
  let seed = 12345;  // jitter: repeatable runs
  const random = () => ((seed = (Math.imul(seed, 1103515245) + 12345) >>> 0) / 2 ** 32);
  const liveEffect = mode.startsWith('live:') ? mode.slice(5) : undefined;

  const assetsEffect = /^(assets|nocard):/.test(mode) ? mode.slice(7) : undefined;

  const device = await Firmware.load(SETTINGS);
  // Home Assistant's values the simulator starts with (its simulator.json's inputs), as the server gives them: the
  // modes that draw them (tiles, media) compared with them, not empty.
  const inputs = startInputs(device.describe().inputs, simulatorSettings());
  for (const [key, value] of Object.entries(inputs)) device.input(key, value);
  const deviceFrames = new Map<number, Frame>();
  const events: Array<{ at: number; key: string; value: string }> = [];
  const liveMessages: Array<{ at: number; message: Uint8Array }> = [];
  const live = new LiveCache();  // what the server keeps for a page that connects
  if (liveEffect) for (const name of device.describe().capabilities) device.capability(name, true);
  const sensed: Sensed = { ...NO_SENSED, acceleration: [0, 1, 0] };
  let sending = false;
  let taps = false;  // whether the live effect takes the taps
  let t = Date.now();
  let last = t;
  let sender: CardSender | undefined;
  let sendingSince = 0, sends = 0, notified = false;
  const sendFiles = (): void => {  // every 14 s, 900 KB in 5 s; one in two stops half-way, and is not heard of again
    if (!sender || t - sendingSince >= 14_000) {
      sender = new CardSender(device, `/replay-${++sends}.bin`, 900 * 1024);
      sendingSince = t;
    }
    sender.to(Math.min(sends % 2 ? 1 : 0.5, (t - sendingSince) / 5000));
    if (sends === 3 && !notified && t - sendingSince > 1000) notified = device.service('notify', { type: '2', content: 'HELLO' });
  };
  // As the server: the time of the step start, then the step.
  const deviceTick = (): void => {
    if (sending) sendFiles();
    if (liveEffect) {  // tilted to and fro, now and then a tap; 14 s of sound, then 6 s of quiet
      sensed.acceleration = [Math.sin(t / 1300) * 0.8, 0.6 + 0.3 * Math.cos(t / 2100), 0.2];
      if (taps && random() < 0.01) sensed.taps++;
      sensed.lux = Math.round(random() * 500);
      sensed.sound_level = t % 20_000 < 14_000 ? -38 + 14 * Math.sin(t / 900) + 10 * Math.sin(t / 95) : -70;
      device.sensed(sensed);
    }
    device.showTime(t);
    device.step(t - last, t);
    last = t;
    const step = device.stepIndex();
    if (!deviceFrames.has(step)) {
      const frame = device.frame().slice();
      deviceFrames.set(step, { hash: device.frameHash(), frame });
    }
    for (const [key, value] of device.events()) events.push({ at: t, key, value });
    for (const message of device.livePending()) {
      live.add(message);
      liveMessages.push({ at: t, message });
    }
  };

  // The start (time known at once, as with Home Assistant connected): splash, then the mode under test.
  const bootEnd = t + 6000;
  while (t < bootEnd) {
    t += 30 + Math.round(random() * 10);
    deviceTick();
  }
  if ((mode.startsWith('assets:') && CARD_PACKS) || mode === 'transfer') {
    device.capability('sd', true);
    for (let i = 0; i < 3; i++) {
      t += 33;
      deviceTick();
    }
  }
  // The mode under test (stream: held by start_stream, no source, the waiting screen).
  const ok = mode === 'stream' ? device.service('start_stream', {})
    : liveEffect ?? assetsEffect ? device.service('start_effect', { name: (liveEffect ?? assetsEffect)! })
    : device.service('mode', { name: mode === 'transfer' ? effectsMode()! : mode });
  if (!ok) throw new Error(`the device refused ${mode}`);
  // A first tap: taken by the effect, or by the display, which may start the next effect (on_tap of the motion
  // capability). Then the effect under test starts again, and no other tap comes.
  if (liveEffect) {
    sensed.taps++;
    for (let i = 0; i < 3; i++) {
      t += 33;
      deviceTick();
    }
    taps = device.status().effect === liveEffect;
    if (!taps) device.service('start_effect', { name: liveEffect });
  }
  // As a page opened after the change: the mirror joins once the new state applies, beyond its presentation delay;
  // a live effect's, past its first periodic snapshot.
  const joinAt = t + (liveEffect ? 12_000 : DELAY_MS + 100);
  while (t < joinAt) {
    t += 30 + Math.round(random() * 10);
    deviceTick();
  }

  // A mode the mirrors cannot draw (paint: its drawing comes from the display's web page): nothing to compare.
  const status = device.status();
  if (liveEffect ? !status.live_followable : !status.mirrorable) return { compared: 0, lines: [], mirrored: false, unknown: 0 };

  // The page connects: a mirror with the device's display state of that moment.
  const mirror = await Mirror.load(pathToFileURL(WEB_MODULE).href, DELAY_MS);
  // The icons a display downloads (remote_icons.h) are not fetched, and it keeps none (its storage is empty): neither
  // the device nor the mirror gets one, both
  // draw without it (each shows one from when it arrives there; tests/controller_test.cpp and the contracts' icons.txt
  // check what they draw then).
  mirror.iconFetcher = async () => new Response(null, { status: 404 });
  // The packs of assets, late; in virtual time, as the rest
  const coming: Array<{ at: number; arrive: () => void }> = [];
  mirror.assetFetcher = ({ name, digest }) => new Promise((resolve) => {
    const bytes = new Uint8Array(readFileSync(join(GENERATED, 'assets', `${name}-${digest}.zsp`)));
    coming.push({ at: t + ASSETS_MS, arrive: () => resolve(bytes) });
  });
  mirror.onAsset = ({ name, size }, outcome) => console.log(`  ${name}: ${size} bytes brought to the mirror, ${outcome}`);
  const display = device.display();
  mirror.setState(display.state, display.text);
  for (const [key, value] of Object.entries(inputs)) mirror.input(key, value);
  events.length = 0;
  for (const message of live.messages()) mirror.live(message);
  liveMessages.length = 0;

  sending = mode === 'transfer';
  const mirrorFrames = new Map<number, Frame>();
  const end = t + durationMs;
  let nextDevice = t + 33;
  let nextMirror = t + 16;
  let delivered = 0, liveDelivered = 0, unknown = 0;
  const knownFrom = t + 1000;  // a live effect's mirror follows within a second of joining
  while (t < end) {
    if (nextDevice <= nextMirror) {
      t = nextDevice;
      deviceTick();
      nextDevice = t + 30 + Math.round(random() * 10);
      continue;
    }
    t = nextMirror;
    nextMirror = t + 16 + random() * 1.4;
    while (delivered < events.length && events[delivered].at + LATENCY_MS <= t) {
      const e = events[delivered++];
      if (e.key === 'display') mirror.setState(e.value);
      else if (e.key === 'notification') mirror.setText(e.value);
      else if (e.key.startsWith('input.')) mirror.input(e.key.slice(6), e.value);
    }
    while (liveDelivered < liveMessages.length && liveMessages[liveDelivered].at + LATENCY_MS <= t)
      mirror.live(liveMessages[liveDelivered++].message);
    while (coming.length && coming[0].at <= t) {
      coming.shift()!.arrive();
      await new Promise(setImmediate);  // handed to the module
    }
    const frame = mirror.render(t);
    if (frame && !mirror.frameKnown && t >= knownFrom) unknown++;
    if (frame && mirror.frameKnown) {  // the paint mode's frames are the device's alone
      const step = Math.floor((t - DELAY_MS) / 33) >>> 0;
      mirrorFrames.set(step, { hash: mirror.frameHash ?? 0, frame: frame.slice() });
    }
  }

  let compared = 0;
  const lines: string[] = [];
  for (const [step, m] of mirrorFrames) {
    const d = deviceFrames.get(step);
    if (!d) continue;
    compared++;
    if (d.hash === m.hash) continue;
    let x0 = Infinity, y0 = Infinity, x1 = -1, y1 = -1, n = 0;
    for (let i = 0; i < d.frame.length; i += 3) {
      if (d.frame[i] === m.frame[i] && d.frame[i + 1] === m.frame[i + 1] && d.frame[i + 2] === m.frame[i + 2]) continue;
      const x = (i / 3) % device.width, y = Math.floor(i / 3 / device.width);
      x0 = Math.min(x0, x); y0 = Math.min(y0, y); x1 = Math.max(x1, x); y1 = Math.max(y1, y); n++;
    }
    lines.push(`step ${step}: ${n} px differ in x ${x0}-${x1}, y ${y0}-${y1}`);
  }
  return { compared, lines, mirrored: true, unknown };
}

/* The effects the device follows live (a live effect that saves its state), every capability present */
async function liveEffects(): Promise<string[]> {
  const device = await Firmware.load(SETTINGS);
  const description = device.describe();
  for (const name of description.capabilities) device.capability(name, true);
  let t = Date.now();
  const steps = (n: number): void => {
    for (let i = 0; i < n; i++, t += 33) {
      device.showTime(t);
      device.step(33, t);
    }
  };
  steps(200);  // the splash
  const found: string[] = [];
  for (const effect of description.effects) {
    device.service('start_effect', { name: effect });
    steps(3);
    if (device.status().live_followable) found.push(effect);
  }
  return found;
}

/* The effects mode of a display with a transfer screen */
function effectsMode(): string | undefined {
  const configured = projectConfig().catalog?.configured;
  return configured?.screens.some(({ slot }) => slot === 'transfer')
    ? configured.modes.find(({ type }) => type === 'effects')?.name : undefined;
}

/* The replays of the display's effects whose type has a pack of assets */
function assetsEffects(): string[] {
  const { assets, catalog } = projectConfig();
  return (catalog?.configured.effects ?? []).flatMap(({ type, name }) => {
    const pack = assets?.find((asset) => asset.name === type);
    return pack ? [`assets:${name}`, ...(pack.sd ? [`nocard:${name}`] : [])] : [];
  });
}

const seconds = Number(process.argv[2] ?? 60);
const asked = process.argv[3];
const modes = asked && asked !== 'live' && asked !== 'assets' ? [asked] : asked ? [] : [...projectConfig().modes, 'stream'];
if (!asked || asked === 'live') modes.push(...(await liveEffects()).map((effect) => `live:${effect}`));
if (!asked || asked === 'assets') modes.push(...assetsEffects());
if (!asked && effectsMode()) modes.push('transfer');
console.log(`${PROJECT}: ${modes.join(', ')}, ${seconds} s each`);
let failed = false;
for (const mode of modes) {
  const { compared, lines, mirrored, unknown } = await replay(mode, seconds * 1000);
  if (!mirrored) {
    console.log(`${mode}: not mirrored (its frames are the device's alone), skipped`);
    continue;
  }
  console.log(`${mode}: ${lines.length} / ${compared} steps differ` +
              (mode.startsWith('live:') ? `, ${unknown} frames unknown after the first second` : ''));
  for (const line of lines.slice(0, REPORTED)) console.log(`  ${line}`);
  if (lines.length > 0 || compared === 0 || unknown > 0) failed = true;
}
if (asked === 'live' && modes.length === 0) console.log('live: no live effect that saves its state');
process.exit(failed ? 1 : 0);
