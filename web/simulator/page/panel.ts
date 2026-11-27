/* Control panel: the same services as Home Assistant, the simulated Home Assistant inputs, and display options. */
import type { Description, PageMessage, Status } from '../shared/messages.js';
import type { LedDisplay } from '../../common/display.js';

const CONDITIONS = ['sunny', 'clear-night', 'partlycloudy', 'cloudy', 'rainy', 'pouring', 'snowy', 'snowy-rainy',
  'hail', 'lightning', 'lightning-rainy', 'fog', 'windy', 'windy-variant', 'exceptional'];

function el<K extends keyof HTMLElementTagNameMap>(tag: K, props: Partial<HTMLElementTagNameMap[K]> = {},
                                                    ...children: (Node | string)[]): HTMLElementTagNameMap[K] {
  const node = Object.assign(document.createElement(tag), props);
  node.append(...children);
  return node;
}

function card(title: string, ...rows: HTMLElement[]): HTMLElement {
  return el('div', { className: 'card' }, el('h2', {}, title), ...rows);
}

export function buildPanel(root: HTMLElement, description: Description, inputs: Record<string, string>,
                           send: (message: PageMessage) => void, display: LedDisplay) {
  const service = (name: string, args: Record<string, string> = {}) => send({ t: 'service', name, args });
  const button = (label: string, onclick: () => void) => el('button', { textContent: label, onclick });

  const modeButtons = new Map<string, HTMLButtonElement>();
  const modeRow = el('div', { className: 'row' });
  for (const mode of description.modes) {
    const b = button(mode, () => service('mode', { name: mode }));
    modeButtons.set(mode, b);
    modeRow.append(b);
  }
  const streamButton = button('stream', () => service('start_stream'));
  const modes = card('Modes', modeRow,
    el('div', { className: 'row' }, button('◄ prev', () => service('mode_prev')), button('next ►', () => service('mode_next'))),
    el('div', { className: 'row' }, streamButton, button('stop stream', () => service('stop_stream'))));

  const effectButtons = new Map<string, HTMLButtonElement>();
  const effectRow = el('div', { className: 'row' });
  for (const effect of description.effects) {
    const b = button(effect, () => service('start_effect', { name: effect }));
    effectButtons.set(effect, b);
    effectRow.append(b);
  }
  const effects = card('Effects', effectRow, el('div', { className: 'row' },
    button('◄ prev', () => service('previous_effect')), button('next ►', () => service('next_effect')),
    button('stop', () => service('stop_effect'))));

  const type = el('select', {}, ...[['0', 'info'], ['1', 'warning'], ['2', 'alert'], ['4', 'text only']]
    .map(([value, label]) => el('option', { value, textContent: label })));
  const content = el('input', { type: 'text', value: 'HELLO FROM HOME ASSISTANT' });
  const timeout = el('input', { type: 'number', value: '0', min: '0', title: 'timeout in s, 0 = one pass' });
  const notify = card('Notification',
    el('div', { className: 'row' }, type, content),
    el('div', { className: 'row' }, el('label', {}, 'timeout s', timeout), button('send', () => {
      const seconds = Number(timeout.value) || 0;
      service(seconds > 0 ? 'notify_timed' : 'notify',
        { type: type.value, content: content.value, ...(seconds > 0 ? { timeout: String(seconds) } : {}) });
    })));

  // Home Assistant values the modes read (description.inputs, "<mode>.<field>"): one card per mode, a list of
  // conditions for a "condition" field, a number otherwise.
  const input = (key: string, value: string) => send({ t: 'input', key, value });
  const fields = new Map<string, HTMLInputElement | HTMLSelectElement>();
  const inputCards: HTMLElement[] = [];
  const byMode = new Map<string, string[]>();
  for (const key of description.inputs) {
    const mode = key.slice(0, key.lastIndexOf('.'));
    byMode.set(mode, [...(byMode.get(mode) ?? []), key]);
  }
  for (const [mode, keys] of byMode) {
    const row = el('div', { className: 'row' });
    for (const key of keys) {
      const field = key.slice(key.lastIndexOf('.') + 1);
      const control: HTMLInputElement | HTMLSelectElement = field === 'condition'
        ? el('select', { onchange: (e: Event) => input(key, (e.target as HTMLSelectElement).value) },
          ...CONDITIONS.map((c) => el('option', { value: c, textContent: c })))
        : el('input', { type: 'number', step: '0.5', onchange: (e: Event) => input(key, (e.target as HTMLInputElement).value) });
      control.value = inputs[key] ?? '';
      fields.set(key, control);
      row.append(el('label', {}, field, control));
    }
    inputCards.push(card(`Home Assistant: ${mode}`, row));
  }

  // As Home Assistant's Brightness number and Display switch: the panels change, not this page (black when off).
  const brightness = el('input', { type: 'range', min: '0', max: '100', value: '100' });
  brightness.oninput = () => send({ t: 'brightness', value: Number(brightness.value) });
  const percent = el('span', { textContent: '100 %' });
  const power = el('input', { type: 'checkbox', checked: true, onchange: () => send({ t: 'display', on: power.checked }) });
  const raw = el('input', { type: 'checkbox', onchange: () => { display.raw = raw.checked; } });
  const device = card('Device',
    el('div', { className: 'row' }, el('label', {}, power, 'display on'),
      el('label', {}, 'brightness', brightness, percent)),
    el('div', { className: 'row' }, el('label', {}, raw, 'raw pixels'),
      button('restart (boot + splash)', () => send({ t: 'restart' }))));

  const logList = el('ol', { className: 'log' });
  const log = card('Native API log', logList);
  log.classList.add('wide');

  root.replaceChildren(modes, effects, notify, ...inputCards, device, log);

  return {
    update(status: Status) {
      for (const [mode, b] of modeButtons) b.classList.toggle('active', mode === status.mode);
      streamButton.classList.toggle('active', status.mode === 'stream');
      for (const [effect, b] of effectButtons) b.classList.toggle('active', effect === status.effect);
      display.setBrightness(status.brightness);
      if (document.activeElement !== brightness) brightness.value = String(status.brightness_percent);
      percent.textContent = `${status.brightness_percent} %`;
      power.checked = status.display_on;
    },
    /* A line of the ESPHome native API, newest first */
    log(line: string) {
      const time = new Date().toLocaleTimeString('fr-FR');
      const item = el('li', {}, el('span', { className: 'time' }, time), line);
      if (line.startsWith('ha:')) item.classList.add('from-ha');
      else if (line.includes('service')) item.classList.add('service');
      logList.prepend(item);
      while (logList.children.length > 14) logList.lastChild?.remove();
    },
    /* A Home Assistant state received by the device: shown in its mode's card */
    setInput(key: string, value: string) {
      const field = fields.get(key);
      if (field && document.activeElement !== field) field.value = value;
    },
  };
}
