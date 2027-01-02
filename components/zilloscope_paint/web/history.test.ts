/* Undo and redo: a gesture's pixels back as they were, and only those still as the gesture left them (what another
   browser drew stays, over the gesture too) */
import assert from 'node:assert/strict';
import { test } from 'node:test';

import { Canvas, apply } from 'zilloscope/common/paint';
import { pixelOps, strokeOps } from './encode';
import { History } from './history';

test('undo sets back only the pixels of the gesture, redo does it again', () => {
  const canvas = new Canvas(35, 25);
  const history = new History();
  const draw = (ops: Uint8Array[]) => ops.forEach((op) => assert.ok(apply(canvas, op)));

  const before = canvas.data.slice();
  draw(strokeOps(3, [255, 0, 0], [[2, 2], [30, 20]]));
  history.record(before, canvas.data);
  const mine = canvas.data.slice();

  draw(strokeOps(1, [0, 0, 255], [[0, 24], [34, 0]]));  // another browser, after
  const both = canvas.data.slice();

  draw(pixelOps(canvas, history.undo(canvas.data)!));
  for (let i = 0; i < canvas.data.length; i += 3) {
    const blue = both[i + 2] === 255 && both[i] === 0;
    if (blue) assert.deepEqual([...canvas.data.subarray(i, i + 3)], [0, 0, 255], 'the other browser\'s line stays');
    else assert.deepEqual([...canvas.data.subarray(i, i + 3)], [0, 0, 0], 'my stroke is gone');
  }
  assert.ok(!history.canUndo && history.canRedo);

  draw(pixelOps(canvas, history.redo(canvas.data)!));
  for (let i = 0; i < canvas.data.length; i += 3)
    if (mine[i] === 255 && !(both[i + 2] === 255 && both[i] === 0)) assert.equal(canvas.data[i], 255);
  assert.ok(history.canUndo && !history.canRedo);
});
