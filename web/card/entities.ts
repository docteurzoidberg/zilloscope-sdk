/* What the card reads from Home Assistant: its configuration, the device's display_state sensor (found by the
   device's name or id), the offline screen's date, and the last display header seen for each sensor (kept in the
   browser, to show an offline display at once). Pure functions, tested without a page (entities.test.ts). */
import type { LedSettings } from '../common/display.js';
import { Mirror, type DisplayHeader } from '../common/mirror.js';
import { wallTime } from '../common/display-state.js';

export interface HassEntity {
  state: string;
  attributes: Record<string, unknown>;
  last_changed?: string;
}
export interface Hass {
  states: Record<string, HassEntity | undefined>;
  services: Record<string, Record<string, unknown>>;
  devices?: Record<string, { id: string; name?: string | null; name_by_user?: string | null }>;
  entities?: Record<string, { entity_id: string; device_id?: string | null }>;
  callService(domain: string, service: string, data?: Record<string, unknown>): Promise<unknown>;
}
export interface CardConfig {
  device?: string;
  entity?: string;
  notification_entity?: string;
  led?: LedSettings;
  frame?: boolean;
  frame_color?: string;
  delay?: number;
  controls?: boolean;
  services?: string;
  relay?: string;
  simulator?: string | string[];
  module_url?: string;
}

const MONTHS = ['JAN', 'FEB', 'MAR', 'APR', 'MAY', 'JUN', 'JUL', 'AUG', 'SEP', 'OCT', 'NOV', 'DEC'];
const CACHE = 'zilloscope-card:';
/* A display_state sensor; Home Assistant adds `_2`, `_3`… to a name already taken (a device removed and added again) */
const DISPLAY_STATE = /_display_state(_\d+)?$/;

export const slug = (text: string) => text.toLowerCase().normalize('NFD').replace(/[̀-ͯ]/g, '')
  .replace(/[^a-z0-9]+/g, '_').replace(/^_|_$/g, '');

/* The display_state sensor of the configured device: `entity` as given, else the sensor of the device of that id or
   name. Other devices may share the display's name (the add-on's media players are named after it): the one with a
   display_state sensor is the display. */
export function resolveEntity(config: CardConfig, hass: Hass): string | undefined {
  if (config.entity) return config.entity;
  const wanted = config.device ?? '';
  const devices = Object.values(hass.devices ?? {});
  const byId = devices.find((d) => d.id === wanted);
  const candidates = byId ? [byId] :
    devices.filter((d) => [d.name_by_user, d.name].some((n) => n && (n === wanted || slug(n) === slug(wanted))));
  const ids = new Set(candidates.map((d) => d.id));
  return Object.values(hass.entities ?? {}).find((e) => !!e.device_id && ids.has(e.device_id) &&
    e.entity_id.startsWith('sensor.') && DISPLAY_STATE.test(e.entity_id))?.entity_id;
}

/* The sensor to read now: the one found before while Home Assistant still has it; found again when it is gone (the
   device removed and added again: its sensor renamed `…_2`) */
export function currentEntity(config: CardConfig, hass: Hass, known: string | undefined): string | undefined {
  if (known && (config.entity || hass.states[known])) return known;
  return resolveEntity(config, hass) ?? known;
}

export function notificationEntity(config: CardConfig, entityId: string): string {
  return config.notification_entity ?? entityId.replace(DISPLAY_STATE, '_display_notification$1');
}

/* Last line of the offline screen: when the sensor became unavailable, as the device writes dates, in its time zone
   (offsetMin: its offset from UTC, the last one it published; undefined: this browser's zone) */
export function offlineSince(entity: HassEntity | undefined, now = new Date(), offsetMin?: number): string {
  const ms = entity?.last_changed ? new Date(entity.last_changed).getTime() : NaN;
  if (Number.isNaN(ms)) return '';
  const at = wallTime(ms, offsetMin), today = wallTime(now.getTime(), offsetMin);
  const time = `${String(at.hour).padStart(2, '0')}:${String(at.minute).padStart(2, '0')}`;
  return at.year === today.year && at.month === today.month && at.day === today.day ? `SINCE ${time}`
    : `SINCE ${at.day} ${MONTHS[at.month - 1]} ${time}`;
}

/* A card added from the dashboard's picker: the first display found */
export function stubConfig(hass: Hass): Partial<CardConfig> {
  const entity = Object.keys(hass.states).find((id) => id.startsWith('sensor.') && DISPLAY_STATE.test(id) &&
    Mirror.header(hass.states[id]?.state) !== undefined);
  const deviceId = entity ? hass.entities?.[entity]?.device_id : undefined;
  const device = deviceId ? hass.devices?.[deviceId] : undefined;
  return device ? { device: device.name_by_user || device.name || deviceId! } : { entity: entity ?? '' };
}

/* The browser's storage may refuse (private browsing, quota) or hold anything under the key: nothing read is
   trusted, nothing written may throw (both happen in the `hass` setter, many times a second). */
type Storage = Pick<globalThis.Storage, 'getItem' | 'setItem'>;

export function readHeader(entityId: string, storage: Storage | undefined = globalThis.localStorage): DisplayHeader | undefined {
  try {
    const value = JSON.parse(storage?.getItem(CACHE + entityId) ?? 'null') as Partial<DisplayHeader> | null;
    if (value && typeof value.project === 'string' && typeof value.fingerprint === 'string' &&
        Number.isInteger(value.width) && Number.isInteger(value.height)) {
      return { project: value.project, fingerprint: value.fingerprint, width: value.width!, height: value.height! };
    }
  } catch {
    // unreadable: as if there were none
  }
  return undefined;
}

export function writeHeader(entityId: string, header: DisplayHeader, storage: Storage | undefined = globalThis.localStorage): void {
  try {
    storage?.setItem(CACHE + entityId, JSON.stringify(header));
  } catch {
    // not kept: the offline screen waits for the device's next state
  }
}
