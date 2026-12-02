/* The entities of the display as ESPHome's web_server tells them (https://esphome.io/web-api): a `state` event on
   /events for each entity when the stream opens, then at each change; a `ping` event with the device's settings
   (title, ota, log, lang, uptime); a `sorting_group` event per group the YAML declares (web_server sorting_groups).
   A command is a POST to /<domain>/<name>/<action>[?<key>=<value>]. Whatever entities the user adds to the YAML
   come the same way: none is known in advance. */

export interface Entity {
  id: string;  // as the events name it: "domain/name" (or "domain-object_id" before ESPHome 2025.8)
  domain: string;
  name: string;
  icon: string;  // mdi:..., '' if the YAML gives none
  category: number;  // 0 none, 1 config, 2 diagnostic
  state: string;  // as web_server writes it: "-62 dBm", "ON"
  history: number[];  // the numeric values received since the stream opened
  at: number;  // Date.now() of its last event
  [key: string]: unknown;  // the rest of the event: value, uom, brightness, color, option, min_value...
}

export interface Device {
  title: string;
  comment: string;
  ota: boolean;  // web_server's firmware upload (POST /update)
  uptime: number;  // seconds, at `at`
  at: number;  // Date.now() of the last ping
}

export interface Group {
  name: string;
  weight: number;
}

export const CATEGORIES = ['Controls', 'Configuration', 'Diagnostic'];
const HISTORY = 120;  // values kept per entity (WiFi signal every 60 s: two hours)
const UNKNOWN_TRIES = 3;  // events of an unknown entity before its details are asked

export const domainOf = (id: string) => (id.includes('/') ? id.split('/')[0] : id.split('-')[0]);

/* The URL of a command (an action and its query, "turn_on?brightness=128") */
export function commandUrl(entity: Pick<Entity, 'id' | 'domain' | 'name'> & { device?: unknown }, action: string): string {
  if (entity.id.includes('/')) {
    const device = typeof entity.device === 'string' && entity.device ? `${encodeURIComponent(entity.device)}/` : '';
    return `/${entity.domain}/${device}${encodeURIComponent(entity.name)}/${action}`;
  }
  return `/${entity.domain}/${entity.id.split('-').slice(1).join('-')}/${action}`;
}

/* The URL of an entity's details, for an entity whose first event the page missed */
export function detailUrl(id: string): string {
  const path = id.includes('/')
    ? id.split('/').map(encodeURIComponent).join('/')
    : `${domainOf(id)}/${encodeURIComponent(id.split('-').slice(1).join('-'))}`;
  return `/${path}?detail=all`;
}

/* The entities, merged from the events; tells whether an event changed anything, and which ids are unknown */
export class Entities {
  readonly byId = new Map<string, Entity>();
  readonly groups: Group[] = CATEGORIES.map((name, weight) => ({ name, weight: weight * 10 }));
  private unknown = new Map<string, number>();

  /* A state event (or an entity's details). Returns 'unknown' for an entity whose details must be asked */
  state(data: Record<string, unknown>): 'changed' | 'unknown' | 'ignored' {
    const id = String(data.name_id ?? data.id ?? '');
    if (!id) return 'ignored';
    const known = this.byId.get(id);
    const { id: _id, name_id: _nameId, ...rest } = data;
    if (known) {
      if (typeof rest.value === 'number') {
        known.history = [...known.history, rest.value].slice(-HISTORY);
      }
      Object.assign(known, rest, { id, domain: known.domain, at: Date.now() });
      return 'changed';
    }
    if (typeof data.name === 'string' && data.name) {
      this.byId.set(id, {
        ...rest,
        id,
        domain: typeof data.domain === 'string' && data.domain ? data.domain : domainOf(id),
        name: data.name,
        icon: typeof data.icon === 'string' ? data.icon : '',
        category: Number(data.entity_category ?? 0) || 0,
        state: typeof data.state === 'string' ? data.state : '',
        history: typeof data.value === 'number' ? [data.value] : [],
        at: Date.now(),
      });
      this.unknown.delete(id);
      return 'changed';
    }
    const seen = (this.unknown.get(id) ?? 0) + 1;
    this.unknown.set(id, seen);
    return seen === UNKNOWN_TRIES ? 'unknown' : 'ignored';
  }

  sortingGroup(data: Record<string, unknown>): boolean {
    const name = String(data.name ?? '');
    if (!name || this.groups.some((g) => g.name === name)) return false;
    this.groups.push({ name, weight: Number(data.sorting_weight ?? 0) });
    this.groups.sort((a, b) => a.weight - b.weight);
    return true;
  }

  /* The group of an entity: its sorting group, else its category */
  groupOf(entity: Entity): string {
    if (typeof entity.sorting_group === 'string' && entity.sorting_group) return entity.sorting_group;
    return CATEGORIES[entity.category] ?? CATEGORIES[0];
  }

  /* The entities in their order: by sorting weight, then by name */
  sorted(filter: (entity: Entity) => boolean = () => true): Entity[] {
    const weight = (e: Entity) => (typeof e.sorting_weight === 'number' ? e.sorting_weight : Number.MAX_SAFE_INTEGER);
    return [...this.byId.values()].filter(filter)
      .sort((a, b) => weight(a) - weight(b) || a.name.toLowerCase().localeCompare(b.name.toLowerCase()));
  }
}

/* A device's settings from a ping event: the first one of the stream has them all, the next ones only the uptime */
export function device(data: Record<string, unknown>, before?: Device): Device {
  return {
    title: typeof data.title === 'string' ? data.title : before?.title ?? '',
    comment: typeof data.comment === 'string' ? data.comment : before?.comment ?? '',
    ota: typeof data.ota === 'boolean' ? data.ota : before?.ota ?? false,
    uptime: Number(data.uptime ?? before?.uptime ?? 0) || 0,
    at: Date.now(),
  };
}

/* "42 s", "12 min", "3 h 05 min", "2 d 03 h" */
export function duration(seconds: number): string {
  const s = Math.max(0, Math.floor(seconds));
  if (s < 60) return `${s} s`;
  const m = Math.floor(s / 60), h = Math.floor(m / 60), d = Math.floor(h / 24);
  if (h < 1) return `${m} min`;
  if (d < 1) return `${h} h ${String(m % 60).padStart(2, '0')} min`;
  return `${d} d ${String(h % 24).padStart(2, '0')} h`;
}

/* "00:24:03", "2 d 03:04:05": a counter for the diagnostics' screen */
export function clock(seconds: number): string {
  const s = Math.max(0, Math.floor(seconds));
  const pad = (n: number) => String(n).padStart(2, '0');
  const time = `${pad(Math.floor(s / 3600) % 24)}:${pad(Math.floor(s / 60) % 60)}:${pad(s % 60)}`;
  return s >= 86400 ? `${Math.floor(s / 86400)} d ${time}` : time;
}

/* 0 to 4 bars for a WiFi signal in dBm */
export function signalBars(dbm: number): number {
  if (!Number.isFinite(dbm)) return 0;
  return dbm >= -55 ? 4 : dbm >= -65 ? 3 : dbm >= -75 ? 2 : dbm >= -85 ? 1 : 0;
}

/* The domains drawn read-only (their state only) */
export const READ_ONLY = new Set(['sensor', 'binary_sensor', 'text_sensor', 'event', 'update']);

/* "#rrggbb" of an entity's {r, g, b}, and the query of a colour */
export function hexColor(color: unknown): string {
  const c = (color ?? {}) as { r?: number; g?: number; b?: number };
  const hex = (n?: number) => (Number(n) || 0).toString(16).padStart(2, '0');
  return `#${hex(c.r)}${hex(c.g)}${hex(c.b)}`;
}

export function colorQuery(hex: string): string {
  const [r, g, b] = (hex.match(/[0-9a-f]{2}/gi) ?? ['0', '0', '0']).map((x) => parseInt(x, 16));
  return `r=${r}&g=${g}&b=${b}`;
}
