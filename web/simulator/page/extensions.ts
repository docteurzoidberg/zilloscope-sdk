/* The Extensions card: the entities the extensions bring (components/zilloscope/extension.h), as Home Assistant sees
   them. Their values as last published; the declared settings and the other writable entities set from here as Home
   Assistant sets them (a setting's value is kept by the display: settings_store.h). */
import type { ExtensionEntity, PageMessage } from '../shared/messages.js';
import { el } from '../../common/dom.js';

type Control = { show(value: string): void };

function control(entity: ExtensionEntity, set: (value: string) => void): [HTMLElement, Control] {
  switch (entity.platform) {
    case 'number': {
      const input = el('input', { type: 'number', min: String(entity.min), max: String(entity.max),
                                  step: String(entity.step), onchange: () => set(input.value) });
      return [el('span', {}, input, entity.unit ? ` ${entity.unit}` : ''),
              { show: (value) => { if (document.activeElement !== input) input.value = value; } }];
    }
    case 'switch': {
      const box = el('input', { type: 'checkbox', onchange: () => set(box.checked ? 'true' : 'false') });
      return [box, { show: (value) => { box.checked = value === 'true'; } }];
    }
    case 'select': {
      const select = el('select', { onchange: () => set(select.value) },
        ...entity.options.map((option) => el('option', { value: option, textContent: option })));
      return [select, { show: (value) => { if (document.activeElement !== select) select.value = value; } }];
    }
    case 'text': {
      const input = el('input', { type: 'text', onchange: () => set(input.value) });
      return [input, { show: (value) => { if (document.activeElement !== input) input.value = value; } }];
    }
    case 'button':
      return [el('button', { textContent: 'press', onclick: () => set('press') }), { show: () => {} }];
    default: {  // the read-only ones: sensors, binary sensors, text sensors, events
      const shown = el('code', {});
      return [shown, { show: (value) => {
        shown.textContent = value === '' ? '–' : entity.unit ? `${value} ${entity.unit}` : value;
      } }];
    }
  }
}

export function buildExtensions(entities: ExtensionEntity[], send: (message: PageMessage) => void) {
  const controls = new Map<string, Control>();
  const rows = entities.map((entity) => {
    const id = `${entity.extension}.${entity.key}`;
    const [input, shown] = control(entity, (value) =>
      send({ t: 'extension', extension: entity.extension, key: entity.key, value }));
    controls.set(id, shown);
    const kind = entity.setting ? 'setting, kept by the display' : entity.platform;
    return el('div', { className: 'row' },
      el('label', { title: `${id} (${kind})` }, `${entity.name}${entity.setting ? ' ⚙' : ''}`, input));
  });
  return {
    card: entities.length ? el('div', { className: 'card' }, el('h2', {}, 'Extensions'), ...rows) : null,
    update(values: Record<string, string> = {}) {
      for (const [id, shown] of controls) shown.show(values[id] ?? '');
    },
  };
}
