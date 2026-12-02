/* The logs tab (elements/logs-view.ts) in a page (happy-dom): lines arriving fast added once a frame, the last
   2 000 kept, the rows drawn by key (a row already shown is the same element after more lines), pause and resume */
import assert from 'node:assert/strict';
import { before, test } from 'node:test';

import { Window } from 'happy-dom';

const window = new Window({ url: 'http://display.local/' });
const frames: (() => void)[] = [];
type Logs = HTMLElement & {
  add(lines: { when: string; level: string; tag: string; text: string }[]): void;
  lines: unknown[];
  updateComplete: Promise<boolean>;
  togglePause(): void;
  renderRoot: ShadowRoot;
};

before(async () => {
  for (const key of ['window', 'document', 'Document', 'HTMLElement', 'customElements', 'CSSStyleSheet', 'ShadowRoot',
                     'Element', 'Node', 'Event', 'CustomEvent', 'MutationObserver', 'localStorage'] as const) {
    Object.defineProperty(globalThis, key, { value: window[key as keyof Window], configurable: true });
  }
  Object.assign(globalThis, {
    requestAnimationFrame: (callback: () => void) => frames.push(callback),
    cancelAnimationFrame: () => undefined,
  });
  await import('./elements/logs-view');
});

const line = (i: number) => ({ when: '12:00:00', level: 'd', tag: 'test', text: `line ${i}` });

async function nextFrame(logs: Logs): Promise<void> {
  for (const callback of frames.splice(0)) callback();
  await logs.updateComplete;
}

const rows = (logs: Logs) => [...logs.renderRoot.querySelectorAll('.line .text')].map((e) => e.textContent);

test('lines added once a frame, the last 2 000 kept, the rows already shown kept', async () => {
  const logs = document.createElement('zs-logs') as Logs;
  document.body.append(logs);
  await logs.updateComplete;
  for (let i = 0; i < 10; i++) logs.add([line(i)]);
  assert.equal(rows(logs).length, 0, 'not before the frame');
  assert.equal(frames.length, 1, 'one frame asked for ten lines');
  await nextFrame(logs);
  assert.deepEqual(rows(logs), Array.from({ length: 10 }, (_, i) => `line ${i}`));
  const fifth = logs.renderRoot.querySelectorAll('.line')[5];
  logs.add([line(10)]);
  await nextFrame(logs);
  assert.equal(logs.renderRoot.querySelectorAll('.line')[5], fifth, 'drawn by key: the same row');
  for (let i = 11; i < 2500; i++) logs.add([line(i)]);
  await nextFrame(logs);
  assert.equal(logs.lines.length, 2000);
  const shown = rows(logs);
  assert.deepEqual([shown.length, shown[0], shown[1999]], [2000, 'line 500', 'line 2499']);
  logs.remove();
});

test('paused: the lines held, then added at the resume', async () => {
  const logs = document.createElement('zs-logs') as Logs;
  document.body.append(logs);
  await logs.updateComplete;
  logs.togglePause();
  logs.add([line(1)]);
  await nextFrame(logs);
  assert.equal(rows(logs).length, 0);
  logs.togglePause();
  await nextFrame(logs);
  assert.deepEqual(rows(logs), ['line 1']);
  logs.remove();
});
