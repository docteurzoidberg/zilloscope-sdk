/* Test bench: try every type the display's build knows, with its options, without changing the YAML. An effect
   (by its type, as the effect "lab"), a screen (by its slot) or a mode's view, defined again on the simulated device
   and on every mirror connected to its simulator (sim/lab.h): the simulator page's, and the Home Assistant cards
   given its address (option simulator:). "Back to the YAML" restarts without them. Common to every project: the
   forms come from the catalog of config.json (components/zilloscope/registry.py, catalog). */
import { el } from './dom.js';
import { PATTERNS, type Catalog, type ClockShift, type LabDefinition, type OptionInfo, type PageMessage,
  type TypeInfo } from '../simulator/shared/messages.js';

type Target = { kind: LabDefinition['kind']; name: string; label: string; types: Record<string, TypeInfo>;
                current?: { type: string; params: Record<string, string> }; how: string };


/* How each slot is seen once defined */
const SLOT_HOW: Record<string, string> = {
  splash: 'Tests: restart',
  waiting: 'Tests: restart without time',
  notification: 'Notification: send',
  ota: 'Tests: OTA ok / OTA error',
  stream_waiting: 'Modes: stream (no source)',
  stream_remote: 'Modes: stream with a source, then Tests: hide the relayed frames',
  offline: 'Tests: offline',
  transfer: 'a file sent to the memory card, in the effects mode',
};

function targets(catalog: Catalog): Target[] {
  const list: Target[] = [];
  // Effects by type, not by the YAML's instances (several per type): tried as the effect "lab".
  list.push({ kind: 'effect', name: 'lab', label: 'effect', types: catalog.effects, how: 'started at once (as "lab")' });
  for (const s of catalog.configured.screens) {
    const types = s.slot === 'notification' ? catalog.notifications : Object.fromEntries(
      Object.entries(catalog.screens).filter(([, t]) => !t.slots?.length || t.slots.includes(s.slot)));
    list.push({ kind: 'screen', name: s.slot, label: `screen: ${s.slot}`, types,
      current: { type: s.type, params: s.params }, how: SLOT_HOW[s.slot] ?? '' });
  }
  for (const m of catalog.configured.modes) {
    const views = catalog.views[m.type];
    if (!views || !m.view) continue;
    list.push({ kind: 'mode', name: m.name, label: `view: ${m.name} (${m.type})`, types: views,
      current: { type: m.view.type, params: m.view.options }, how: 'shown at once' });
  }
  return list;
}

/* Why a value of an option would be refused by the YAML's schema (its kind, its bounds, its choices), or null: the
   bench does not try a value the device could never have */
export function optionProblem(option: OptionInfo, value: string): string | null {
  if (option.kind === 'int' || option.kind === 'float') {
    const n = Number(value);
    if (!/^[+-]?(\d+\.?\d*|\.\d+)(e[+-]?\d+)?$/i.test(value) || !Number.isFinite(n)) return `${option.name}: not a number`;
    if (option.kind === 'int' && !Number.isInteger(n)) return `${option.name}: a whole number`;
    if ((option.min !== undefined && n < option.min) || (option.max !== undefined && n > option.max)) {
      return `${option.name}: ${option.min ?? '…'} to ${option.max ?? '…'}`;
    }
  } else if (option.kind === 'choice' && option.choices && !option.choices.includes(value)) {
    return `${option.name}: one of ${option.choices.join(', ')}`;
  } else if (option.kind === 'bool' && value !== 'true' && value !== 'false') {
    return `${option.name}: true or false`;
  }
  return null;
}

/* One option's control: empty = the type's default (not sent) */
function control(option: OptionInfo, value: string | undefined): { node: HTMLElement; read: () => string | undefined } {
  const title = [option.hint, option.default !== undefined ? `default ${option.default}` : '']
    .filter(Boolean).join(' · ');
  if (option.kind === 'bool' || option.kind === 'choice') {
    const values = option.kind === 'bool' ? ['true', 'false'] : option.choices ?? [];
    const select = el('select', { title },
      el('option', { value: '', textContent: option.default !== undefined ? `(${option.default})` : '(default)' }),
      ...values.map((v) => el('option', { value: v, textContent: v })));
    select.value = value ?? '';
    return { node: select, read: () => select.value || undefined };
  }
  if (option.kind === 'color') {
    const use = el('input', { type: 'checkbox', checked: value !== undefined, title: 'set (else the default)' });
    const color = el('input', { type: 'color', value: value ?? '#ffffff', title });
    color.oninput = () => { use.checked = true; };
    return { node: el('span', {}, use, color), read: () => (use.checked ? color.value : undefined) };
  }
  const numeric = option.kind === 'int' || option.kind === 'float';
  const input = el('input', { type: numeric ? 'number' : 'text', value: value ?? '', title,
    placeholder: option.default ?? (option.hint ? option.hint.split(' ')[0] : '') });
  if (numeric) {
    input.step = option.kind === 'int' ? '1' : '0.05';
    if (option.min !== undefined) input.min = String(option.min);
    if (option.max !== undefined) input.max = String(option.max);
  }
  if (!numeric) input.size = 28;
  // A number field empties what is not a number: said as such (optionProblem refuses it), not taken as the default
  const read = () => input.value.trim() || (numeric && input.validity?.badInput ? 'not a number' : undefined);
  return { node: input, read };
}

/* Local date and time for <input type=datetime-local> */
function localInput(date: Date): string {
  const p = (n: number) => String(n).padStart(2, '0');
  return `${date.getFullYear()}-${p(date.getMonth() + 1)}-${p(date.getDate())}T${p(date.getHours())}:` +
    `${p(date.getMinutes())}:${p(date.getSeconds())}`;
}

/* "+2 d 03:04:05" */
function describeShift(ms: number): string {
  if (!ms) return 'real time';
  const sign = ms < 0 ? '-' : '+';
  let s = Math.round(Math.abs(ms) / 1000);
  const days = Math.floor(s / 86400);
  s %= 86400;
  const p = (n: number) => String(n).padStart(2, '0');
  return `${sign}${days ? `${days} d ` : ''}${p(Math.floor(s / 3600))}:${p(Math.floor(s / 60) % 60)}:${p(s % 60)}`;
}

/* The time shown by the simulated device: a date and time (it then runs from there), or the real time again.
   Midnight, another day, another season (effects and views that depend on the date). */
function clockRow(send: (message: PageMessage) => void) {
  const input = el('input', { type: 'datetime-local', step: '1', title: 'time shown by the device, then it runs' });
  const shift = el('span', { className: 'muted', textContent: 'real time' });
  let offset = 0;
  const setAt = (date: Date) => send({ t: 'clock', offset_ms: date.getTime() - Date.now() });
  const beforeMidnight = () => {
    const d = new Date(Date.now() + offset);
    d.setHours(23, 59, 50, 0);
    setAt(d);
  };
  const node = el('div', { className: 'row lab-clock' }, el('label', {}, 'time', input),
    el('button', { textContent: 'set', onclick: () => { if (input.value) setAt(new Date(input.value)); } }),
    el('button', { textContent: '23:59:50', title: 'ten seconds before midnight, on the day shown', onclick: beforeMidnight }),
    el('button', { textContent: 'real time', onclick: () => send({ t: 'clock', offset_ms: 0 }) }), shift);
  const update = (clock: ClockShift) => {
    offset = clock.offset_ms;
    shift.textContent = describeShift(offset);
    if (document.activeElement !== input) input.value = localInput(new Date(Date.now() + offset));
  };
  update({ offset_ms: 0, from_ms: 0, previous_ms: 0 });
  return { node, update };
}

/* Built-in E1.31 sources of the simulator (server/e131-source.ts): the stream mode without any tool. Two, to try the
   arbitration (source 1 wins at equal priority); stop sends the stream termination. */
function sourceRow(send: (message: PageMessage) => void): HTMLElement {
  const slot = el('select', { title: 'two sources: the higher priority wins, source 1 at equal priority' },
    el('option', { value: '1', textContent: 'source 1' }), el('option', { value: '2', textContent: 'source 2' }));
  const pattern = el('select', {}, ...PATTERNS.map((p) => el('option', { value: p, textContent: p })));
  const priority = el('input', { type: 'number', min: '0', max: '200', value: '100', title: 'sACN priority, 0 to 200' });
  const color = el('input', { type: 'color', value: '#ff0000', title: 'color of the solid pattern' });
  return el('div', { className: 'row lab-source' }, el('label', {}, 'E1.31', slot), pattern,
    el('label', {}, 'priority', priority), color,
    el('button', { textContent: 'start', onclick: () => send({ t: 'source', slot: Number(slot.value), pattern: pattern.value,
      priority: Number(priority.value) || 0, color: color.value }) }),
    el('button', { textContent: 'stop', title: 'with the stream termination packets', onclick: () =>
      send({ t: 'source_stop', slot: Number(slot.value) }) }));
}

export type LabNode = HTMLElement & { setClock(clock: ClockShift): void };

/* The bench's form; `title`: its heading (none in the card, whose <details> names it) */
export function buildLab(catalog: Catalog, send: (message: PageMessage) => void, className = 'card wide',
                         title: string | null = 'Test bench'): LabNode {
  const all = targets(catalog);
  const target = el('select', {}, ...all.map((t, i) => el('option', { value: String(i), textContent: t.label })));
  const type = el('select');
  const form = el('div', { className: 'row lab-options' });
  const how = el('div', { className: 'row lab-how' });
  const problem = el('div', { className: 'row lab-problem' });
  let readers: [OptionInfo, () => string | undefined][] = [];

  const showOptions = () => {
    const t = all[Number(target.value)];
    const info = t.types[type.value];
    const same = t.current && t.current.type === type.value ? t.current.params : {};
    readers = [];
    form.replaceChildren(...(info?.options ?? []).map((option) => {
      const c = control(option, same[option.name]);
      readers.push([option, c.read]);
      return el('label', {}, option.name, c.node);
    }));
    if (!info?.options.length) form.append(el('span', { className: 'muted', textContent: 'no options' }));
    how.textContent = t.how ? `seen: ${t.how}` : '';
  };
  const showTypes = () => {
    const t = all[Number(target.value)];
    type.replaceChildren(...Object.keys(t.types).map((name) => el('option', { value: name, textContent: name })));
    if (t.current && t.types[t.current.type]) type.value = t.current.type;
    showOptions();
  };
  target.onchange = showTypes;
  type.onchange = showOptions;
  showTypes();

  const apply = () => {
    const t = all[Number(target.value)];
    const params: Record<string, string> = {};
    const problems: string[] = [];
    for (const [option, read] of readers) {
      const value = read();
      if (value === undefined) continue;
      const wrong = optionProblem(option, value);
      if (wrong) problems.push(wrong);
      params[option.name] = value;
    }
    problem.textContent = problems.length ? `not applied, the YAML would refuse it: ${problems.join('; ')}` : '';
    if (problems.length) return;
    if (t.kind === 'mode') {
      // A mode keeps its own options (its platform's); the view's come with `view` = its type (registry.py).
      const mode = catalog.configured.modes.find((m) => m.name === t.name)!;
      send({ t: 'lab', definition: { kind: 'mode', name: t.name, type: mode.type,
        params: { ...mode.params, ...params, view: type.value } } });
    } else {
      send({ t: 'lab', definition: { kind: t.kind, name: t.name, type: type.value, params } });
    }
  };
  const clock = clockRow(send);
  const node = el('div', { className }, ...(title ? [el('h2', {}, title)] : []),
    el('div', { className: 'row' }, el('label', {}, 'what', target), el('label', {}, 'type', type),
      el('button', { textContent: 'apply', onclick: apply }),
      el('button', { textContent: 'back to the YAML', onclick: () => send({ t: 'lab_reset' }) })),
    form, problem, how, clock.node, sourceRow(send));
  return Object.assign(node, { setClock: clock.update });
}
