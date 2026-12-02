/* The card's controls (option `controls: true`, for tests; dashboards use standard cards): buttons for the device's
   ESPHome services, its modes and effects as its mirror lists them, highlighted as the device publishes them. */
import type { Mirror } from '../common/mirror.js';
import type { CardConfig, Hass } from './entities.js';

const NOTIFICATION_TYPES: [string, string][] = [['0', 'info'], ['1', 'warning'], ['2', 'alert'], ['4', 'text only']];

/* ESPHome name of the device's services (esphome.<name>_mode): `services`, else the only one with a mode list */
export function servicePrefix(config: CardConfig | undefined, hass: Hass | undefined): string | undefined {
  if (config?.services) return config.services;
  const services = Object.keys(hass?.services.esphome ?? {});
  const names = services.filter((s) => s.endsWith('_mode_next')).map((s) => s.slice(0, -'_mode_next'.length));
  return names.length === 1 ? names[0] : undefined;
}

export class Controls {
  constructor(private readonly box: HTMLElement, private readonly config: () => CardConfig | undefined,
              private readonly hass: () => Hass | undefined, private readonly raw: (on: boolean) => void) {}

  /* The buttons of this mirror's modes and effects */
  build(mirror: Mirror): void {
    const box = this.box;
    box.hidden = false;
    box.replaceChildren();
    const el = <K extends keyof HTMLElementTagNameMap>(tag: K, props: Partial<HTMLElementTagNameMap[K]> = {},
      ...children: (Node | string)[]): HTMLElementTagNameMap[K] => {
      const node = Object.assign(document.createElement(tag), props);
      node.append(...children);
      return node;
    };
    const button = (text: string, onclick: () => void, data: Record<string, string> = {}, label = '') => {
      const b = el('button', { textContent: text, onclick });
      if (label) b.setAttribute('aria-label', label);
      Object.assign(b.dataset, data);
      return b;
    };
    const section = (label: string, ...rows: HTMLElement[]) =>
      el('div', {}, el('div', { className: 'label', textContent: label }), ...rows);

    const modes = el('div', { className: 'row' },
      ...mirror.list('modes').map((m) => button(m, () => this.call('mode', { name: m }), { mode: m })),
      button('◄', () => this.call('mode_prev'), {}, 'previous mode'), button('►', () => this.call('mode_next'), {}, 'next mode'),
      button('stream', () => this.call('start_stream'), { mode: 'stream' }),
      button('■', () => this.call('stop_stream'), {}, 'stop the stream'));
    const effects = el('div', { className: 'row' },
      ...mirror.list('effects').map((e) => button(e, () => this.call('start_effect', { name: e }), { effect: e })),
      button('◄', () => this.call('previous_effect'), {}, 'previous effect'),
      button('►', () => this.call('next_effect'), {}, 'next effect'), button('stop', () => this.call('stop_effect')));
    const type = el('select', {}, ...NOTIFICATION_TYPES.map(([value, label]) => el('option', { value, textContent: label })));
    type.setAttribute('aria-label', 'notification type');
    const content = el('input', { type: 'text', value: 'HELLO FROM HOME ASSISTANT' });
    content.setAttribute('aria-label', 'notification text');
    const timeout = el('input', { type: 'number', value: '0', min: '0', title: 'timeout in s, 0 = one scroll pass' });
    timeout.setAttribute('aria-label', 'timeout in seconds');
    const send = () => {
      const seconds = Number(timeout.value) || 0;
      if (!content.value.trim()) return;
      if (seconds > 0) this.call('notify_timed', { type: Number(type.value), content: content.value, timeout: seconds });
      else this.call('notify', { type: Number(type.value), content: content.value });
    };
    content.addEventListener('keydown', (e) => { if (e.key === 'Enter') send(); });
    const raw = el('input', { type: 'checkbox', onchange: () => this.raw(raw.checked) });
    box.append(section('Modes', modes), section('Effects', effects),
      section('Notification', el('div', { className: 'row' }, type, content, timeout, button('send', send))),
      section('Card', el('div', { className: 'row' }, el('label', {}, raw, 'raw pixels'), el('span', { className: 'status' }))));
  }

  /* Current mode and effect, as the device publishes them */
  highlight(mode: string, modeType: string, effect: string): void {
    this.box.querySelectorAll<HTMLButtonElement>('button[data-mode]').forEach((b) =>
      b.classList.toggle('on', b.dataset.mode === mode));
    this.box.querySelectorAll<HTMLButtonElement>('button[data-effect]').forEach((b) =>
      b.classList.toggle('on', modeType === 'effects' && b.dataset.effect === effect));
  }

  private call(service: string, data: Record<string, unknown> = {}): void {
    const hass = this.hass();
    const prefix = servicePrefix(this.config(), hass);
    if (!hass || !prefix) {
      this.status('several devices: set "services:" (the ESPHome name) in the card configuration');
      return;
    }
    this.status(`esphome.${prefix}_${service}`);
    hass.callService('esphome', `${prefix}_${service}`, data).catch((error: { message?: string }) => {
      this.status(`esphome.${prefix}_${service}: ${error?.message ?? 'failed'}`);
    });
  }

  private status(text: string): void {
    const status = this.box.querySelector('.status');
    if (status) status.textContent = text;
  }
}
