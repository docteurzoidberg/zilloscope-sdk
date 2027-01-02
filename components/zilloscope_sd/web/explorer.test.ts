import assert from 'node:assert/strict';
import { test } from 'node:test';

import { CardError, type CardEntry } from 'zilloscope/common/card-files';
import {
  canMove, childPath, crumbs, dateText, durationText, isOwn, lossText, nameProblem, parentPath, plural, problemText, seconds, sizeText, sorted,
  useless,
} from './explorer';

const entry = (name: string, size = 0, modified = 0, folder = false): CardEntry => ({ name, size, modified, folder });

test('paths', () => {
  assert.equal(childPath('/', 'a'), '/a');
  assert.equal(childPath('/a', 'b'), '/a/b');
  assert.equal(parentPath('/a/b'), '/a');
  assert.equal(parentPath('/a'), '/');
  assert.deepEqual(crumbs('/'), [{ name: 'SD', path: '/' }]);
  assert.deepEqual(crumbs('/a/b').map((c) => c.path), ['/', '/a', '/a/b']);
});

test("the display's own folder, however it is written", () => {
  for (const path of ['/zilloscope', '/ZilloScope/assets/a.zsp']) assert.ok(isOwn(path), path);
  for (const path of ['/', '/zilloscope2', '/a/zilloscope']) assert.ok(!isOwn(path), path);
});

test('the order: folders first, numbers as numbers, equal sizes by name', () => {
  const all = [entry('b10', 5), entry('b2', 5), entry('a', 9), entry('z', 0, 0, true)];
  const names = (key: 'name' | 'size', down = false) => sorted(all, key, down).map((e) => e.name);
  assert.deepEqual(names('name'), ['z', 'a', 'b2', 'b10']);
  assert.deepEqual(names('name', true), ['z', 'b10', 'b2', 'a']);
  assert.deepEqual(names('size'), ['z', 'b2', 'b10', 'a']);
  assert.deepEqual(names('size', true), ['z', 'a', 'b2', 'b10']);
});

test('the names FAT takes', () => {
  for (const name of ['été.png', '.hidden', 'a b', "l'image"]) assert.equal(nameProblem(name), '', name);
  for (const name of ['', '  ', 'a/b', 'a:b', 'what?', 'end.', 'end ', 'a\nb']) assert.notEqual(nameProblem(name), '', name);
});

test('where files can be moved', () => {
  assert.ok(canMove('/a', ['x'], '/'));
  assert.ok(canMove('/', ['a'], '/ab'));
  assert.ok(!canMove('/a', ['x'], '/a'));
  assert.ok(!canMove('/', ['a'], '/a'));
  assert.ok(!canMove('/', ['a'], '/a/b'));
  assert.ok(!canMove('/', ['x'], '/zilloscope'));
});

test('the files of no use, and why', () => {
  assert.deepEqual(useless('/zilloscope/assets/fighters-7f1278f1.zsp'),
    { name: 'fighters', why: 'pictures of an effect, which this firmware does not use' });
  assert.match(useless('/zilloscope/assets/fighters-7f1278f1.zsp.0000abcd.zspart').why, /cut/);
});

test('texts', () => {
  assert.equal(seconds(1000, 100), 10);
  assert.deepEqual([0.2, 59, 90, 3600, 5400].map(durationText), ['1 s', '59 s', '2 min', '1 h 00', '1 h 30']);
  assert.deepEqual([0, 900, 1024, 2500000].map(sizeText), ['0 B', '900 B', '1 KB', '2.4 MB']);
  assert.equal(dateText(0), '');
  assert.notEqual(dateText(1767225600), '');
  assert.deepEqual([plural(1, 'file'), plural(2, 'file')], ['1 file', '2 files']);
  assert.equal(lossText(['/a.zsi']), '');
  assert.match(lossText(['/zilloscope/1.zsi']), /drawing/);
  assert.match(lossText(['/zilloscope/assets/a-1.zsp']), /effect/);
  assert.match(problemText(new CardError('no_room', 409)), /room/);
  assert.match(problemText(new CardError('new_one', 409)), /new_one/);
  assert.match(problemText(new TypeError('fetch failed')), /does not answer/);
});
