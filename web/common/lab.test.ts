/* The test bench's form (lab.ts), built from a catalog in a page (happy-dom): what it offers for each target, the
   values of the YAML shown first, and the definitions it sends. */
import assert from 'node:assert/strict';
import { before, test } from 'node:test';

import { Window } from 'happy-dom';

import type { Catalog, PageMessage } from '../simulator/shared/messages';

const window = new Window({ url: 'http://localhost:8771/' });
let buildLab: typeof import('./lab').buildLab;
let optionProblem: typeof import('./lab').optionProblem;
before(async () => {
  for (const key of ['window', 'document', 'HTMLElement', 'Node'] as const) {
    Object.defineProperty(globalThis, key, { value: key === 'window' ? window : window[key], configurable: true });
  }
  ({ buildLab, optionProblem } = await import('./lab'));
});

const CATALOG: Catalog = {
  effects: {
    fire: { options: [{ name: 'speed', kind: 'float', default: '1', min: 0, max: 4 },
                      { name: 'palette', kind: 'choice', choices: ['warm', 'cold'] }] },
    plasma: { options: [] },
  },
  screens: {
    logo: { options: [{ name: 'color', kind: 'color' }], slots: ['splash'] },
    bar: { options: [], slots: ['ota'] },
    plain: { options: [] },
  },
  notifications: { banner: { options: [{ name: 'speed', kind: 'int', min: 1, max: 9 }] } },
  views: { clock: { digital: { options: [{ name: 'seconds', kind: 'bool' }] }, analog: { options: [] } } },
  configured: {
    screens: [{ slot: 'splash', type: 'logo', params: { color: '#ff0000' } },
              { slot: 'notification', type: 'banner', params: {} }],
    modes: [{ name: 'time', type: 'clock', params: { format: '24h' }, view: { type: 'digital', options: { seconds: 'true' } } },
            { name: 'effects', type: 'effects', params: {}, view: null }],
    effects: [],
  },
};

function bench() {
  const sent: PageMessage[] = [];
  const node = buildLab(CATALOG, (m) => sent.push(m), 'card', null);
  window.document.body.replaceChildren(node as never);
  const [target, type] = [...node.querySelectorAll('select')].slice(0, 2) as HTMLSelectElement[];
  const choose = (select: HTMLSelectElement, label: string) => {
    select.value = [...select.options].find((o) => o.textContent === label)!.value;
    select.onchange!(new window.Event('change') as never);
  };
  const button = (label: string) => [...node.querySelectorAll('button')].find((b) => b.textContent === label)!;
  const options = () => [...node.querySelectorAll('.lab-options label')].map((l) => l.firstChild!.textContent);
  return { node, sent, target, type, choose, button, options };
}

test('the targets: effects by type, each configured screen, each mode with a view', () => {
  const { target } = bench();
  assert.deepEqual([...target.options].map((o) => o.textContent),
                   ['effect', 'screen: splash', 'screen: notification', 'view: time (clock)']);
});

test('a slot offers the screens made for it or for any slot, the YAML\'s first with its values', () => {
  const { node, target, type, choose, options } = bench();
  choose(target, 'screen: splash');
  assert.deepEqual([...type.options].map((o) => o.textContent), ['logo', 'plain'], 'not the OTA\'s bar');
  assert.equal(type.value, 'logo');
  assert.deepEqual(options(), ['color']);
  const [use, color] = [...node.querySelectorAll('.lab-options input')] as HTMLInputElement[];
  assert.equal(use.checked, true);
  assert.equal(color.value, '#ff0000');
  choose(type, 'plain');
  assert.equal(node.querySelector('.lab-options')!.textContent, 'no options');
});

test('an effect: the options set are sent, the empty ones left to their default', () => {
  const { node, sent, button } = bench();
  const [speed] = [...node.querySelectorAll('.lab-options input')] as HTMLInputElement[];
  assert.equal(speed.min, '0');
  assert.equal(speed.max, '4');
  speed.value = ' 2.5 ';
  button('apply').click();
  assert.deepEqual(sent, [{ t: 'lab', definition: { kind: 'effect', name: 'lab', type: 'fire', params: { speed: '2.5' } } }]);
});

test('a value the YAML would refuse is not sent: the bounds, a number, the choices', () => {
  const { node, sent, button } = bench();
  const [speed] = [...node.querySelectorAll('.lab-options input')] as HTMLInputElement[];
  for (const wrong of ['9', '-1']) {  // a browser empties a number field of what is not a number (optionProblem)
    speed.value = wrong;
    button('apply').click();
    assert.deepEqual(sent, [], wrong);
    assert.match(node.querySelector('.lab-problem')!.textContent!, /not applied, the YAML would refuse it: speed: /);
  }
  speed.value = '4';
  button('apply').click();
  assert.equal(sent.length, 1, 'at the bound');
  assert.equal(node.querySelector('.lab-problem')!.textContent, '', 'the message gone');
});

test('optionProblem: each kind', () => {
  const int = { name: 'n', kind: 'int' as const, min: 1, max: 9 };
  assert.equal(optionProblem(int, '3'), null);
  assert.equal(optionProblem(int, '2.5'), 'n: a whole number');
  assert.equal(optionProblem(int, '10'), 'n: 1 to 9');
  assert.equal(optionProblem({ name: 'f', kind: 'float', min: 0 }, '1e3'), null, 'no upper bound');
  assert.equal(optionProblem({ name: 'p', kind: 'choice', choices: ['warm', 'cold'] }, 'hot'), 'p: one of warm, cold');
  assert.equal(optionProblem({ name: 'b', kind: 'bool' }, 'yes'), 'b: true or false');
  assert.equal(optionProblem({ name: 't', kind: 'text' }, 'anything'), null);
  for (const wrong of ['nan', 'Infinity', '1e999', '2 fast', 'not a number']) {
    assert.equal(optionProblem(int, wrong), 'n: not a number', wrong);
  }
});

test('a mode\'s view: the mode keeps its own options, the view\'s come with its type', () => {
  const { sent, target, type, choose, button, options } = bench();
  choose(target, 'view: time (clock)');
  assert.equal(type.value, 'digital');
  assert.deepEqual(options(), ['seconds']);
  button('apply').click();
  assert.deepEqual(sent, [{ t: 'lab', definition: { kind: 'mode', name: 'time', type: 'clock',
                                                    params: { format: '24h', seconds: 'true', view: 'digital' } } }]);
});

test('back to the YAML, the real time, and the shift shown', () => {
  const { node, sent, button } = bench();
  button('back to the YAML').click();
  button('real time').click();
  assert.deepEqual(sent, [{ t: 'lab_reset' }, { t: 'clock', offset_ms: 0 }]);
  node.setClock({ offset_ms: 90_061_000, from_ms: 0, previous_ms: 0 });
  assert.equal(node.querySelector('.lab-clock .muted')!.textContent, '+1 d 01:01:01');
  node.setClock({ offset_ms: -3_600_000, from_ms: 0, previous_ms: 0 });
  assert.equal(node.querySelector('.lab-clock .muted')!.textContent, '-01:00:00');
});
