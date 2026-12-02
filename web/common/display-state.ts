/* The display state a device publishes (its display_state sensor, the page's STATE): its fields, by position, as
   components/zilloscope/display_state.h writes them. Only the mirror module (WebAssembly) decodes it whole; the web
   code reads a few fields through these names.
   "2;project;width;height;fingerprint;at;state;since;mode;effect;effect_since;ntype;nsince;ntimeout;brightness;
    seed;live;clock;shift" */

export const DISPLAY_STATE_VERSION = '2';

export const Field = {
  VERSION: 0,
  PROJECT: 1,
  WIDTH: 2,
  HEIGHT: 3,
  FINGERPRINT: 4,
  AT: 5,
  STATE: 6,
  SINCE: 7,
  MODE: 8,
  EFFECT: 9,
  EFFECT_SINCE: 10,
  NOTIFICATION_TYPE: 11,
  NOTIFICATION_SINCE: 12,
  NOTIFICATION_TIMEOUT: 13,
  BRIGHTNESS: 14,
  SEED: 15,
  LIVE: 16,  // optional from here (an older device)
  CLOCK: 17,
  SHIFT: 18,
} as const;

/* The fields of a display state of this version, undefined for another or a truncated one */
export function displayFields(state: string | undefined): string[] | undefined {
  const f = state?.split(';');
  return f && f.length >= Field.LIVE && f[Field.VERSION] === DISPLAY_STATE_VERSION ? f : undefined;
}
