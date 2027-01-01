// Bakes the figures and the places of the fighters effect: node art/generate.mjs, from the component's folder.
// Writes fighters.zsp, the pack of assets (fighters_pictures.h: its sections), and fighters_cast.h. pairs.txt: the poses that follow each other,
// fighter by fighter, as list_pairs.cpp counts them in many matches. A picture is a byte per run of a colour: the
// colour in the low 6 bits (0: nothing there), the length in the high 2 (1 to 3; 0: the next byte is the length).
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { J, WHO, LIMP, pose_of, mixed, figure } from './figures.mjs';
import { PLACES } from './places.mjs';

const out = path.join(path.dirname(new URL(import.meta.url).pathname), '..');
const SCALE = 0.78;
const poses = Object.keys(J);
const pairs = fs.readFileSync(path.join(out, 'art/pairs.txt'), 'utf8').trim().split('\n').map((p) => p.split(/[ >]/));
// As fx::word: red in the low byte.
const word = (c) => ((c & 255) << 16) | (c & 0xff00) | (c >> 16);
const note = '// Written by art/generate.mjs: change the drawings there, not here.\n';

const sections = {};
const words = (list) => { const b = Buffer.alloc(list.length * 4); list.forEach((c, i) => b.writeUInt32LE(c, i * 4)); return b; };

function encode(p, colour) {
  const bytes = [];
  for (let y = 0; y < p.h; y++) {
    let x = 0;
    while (x < p.w) {
      const at = (i) => { const k = y * p.w + i; return p.a[k] ? colour(p.d[k * 3], p.d[k * 3 + 1], p.d[k * 3 + 2]) : 0; };
      const c = at(x);
      let n = 1;
      while (x + n < p.w && n < 255 && at(x + n) === c) n++;
      if (n <= 3) bytes.push((n << 6) | c); else bytes.push(c, n);
      x += n;
    }
  }
  return bytes;
}
function cropped(p) {
  let x0 = p.w, x1 = -1, y0 = p.h, y1 = -1;
  for (let y = 0; y < p.h; y++) for (let x = 0; x < p.w; x++) if (p.a[y * p.w + x]) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
  const w = x1 - x0 + 1, h = y1 - y0 + 1, d = new Uint8Array(w * h * 3), a = new Uint8Array(w * h);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const k = (y + y0) * p.w + x + x0; a[y * w + x] = p.a[k]; for (let n = 0; n < 3; n++) d[(y * w + x) * 3 + n] = p.d[k * 3 + n]; }
  return { w, h, d, a, ox: p.ox + x0, oy: p.oy + y0 };
}

WHO.forEach((who, w) => {
  const colours = new Map(), data = [], pictures = [], between = [];
  const colour = (r, g, b) => { const k = (r << 16) | (g << 8) | b; if (!colours.has(k)) colours.set(k, colours.size + 1); return colours.get(k); };
  const bake = (joints, limp) => { const p = cropped(figure(w, joints, pictures.length & 3, SCALE, limp)); const b = Buffer.alloc(8); b.writeUInt32LE(data.length); b.writeUInt8(p.w, 4); b.writeUInt8(p.h, 5); b.writeInt8(p.ox, 6); b.writeInt8(p.oy, 7); pictures.push(b); data.push(...encode(p, colour)); };
  for (const name of poses) bake(pose_of(w, name), LIMP.includes(name));
  for (const [, from, to] of pairs.filter((p) => +p[0] === w)) { between.push([poses.indexOf(from) * 256 + poses.indexOf(to), pictures.length]); bake(mixed(pose_of(w, from), pose_of(w, to), 0.5), LIMP.includes(to)); }
  if (colours.size > 63) throw new Error(`${who.name}: ${colours.size} colours`);
  between.sort((a, b) => a[0] - b[0]);
  const id = who.name.toLowerCase();
  sections[`${id}_colors`] = words([0, ...colours.keys()].map(word));
  sections[`${id}_sprites`] = Buffer.concat(pictures);
  sections[`${id}_betweens`] = Buffer.concat(between.map(([k, n]) => { const b = Buffer.alloc(4); b.writeUInt16LE(k); b.writeUInt16LE(n, 2); return b; }));
  sections[`${id}_runs`] = Buffer.from(data);
  console.log(who.name, pictures.length, 'pictures', data.length, 'bytes', colours.size, 'colours');
});
fs.writeFileSync(path.join(out, 'fighters_cast.h'), `#pragma once\n${note}// Who fights, and the poses they are drawn in.
#include <cstdint>

#include "../zilloscope_gfx/color.h"

namespace megazillo {
namespace fighters {

enum class Pose : uint8_t {
${poses.map((p) => `  ${p.replace(/([a-z])([A-Z0-9])/g, '$1_$2').toUpperCase()},`).join('\n')}
};
constexpr int kPoses = ${poses.length};
constexpr int kFighters = ${WHO.length};

struct Character {
  const char *name;
  zilloscope::Rgb hue;
};
constexpr Character kCharacters[kFighters] = {
${WHO.map((who) => `    {"${who.name}", {${who.hue.join(', ')}}},`).join('\n')}
};

}  // namespace fighters
}  // namespace megazillo
`);

for (const [name, make] of Object.entries(PLACES)) {
  const list = [], shades = [], all = [];
  make().forEach((p, n) => {
    for (let step = 2; new Set(p.a.reduce((l, a, k) => (a ? (l.push((p.d[k * 3] << 16) | (p.d[k * 3 + 1] << 8) | p.d[k * 3 + 2]), l) : l), [])).size > 255; step += 2) p.d = p.d.map((v) => Math.min(255, Math.round(v / step) * step));   // shades nobody can tell apart
    const colours = new Map(); let y0 = 64, y1 = -1;
    for (let y = 0; y < 52; y++) for (let x = 0; x < p.w; x++) if (p.a[y * p.w + x]) { y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
    const cells = [];
    for (let y = y0; y <= y1; y++) for (let x = 0; x < p.w; x++) { const k = y * p.w + x; if (!p.a[k]) { cells.push(0); continue; } const c = (p.d[k * 3] << 16) | (p.d[k * 3 + 1] << 8) | p.d[k * 3 + 2]; if (!colours.has(c)) colours.set(c, colours.size + 1); cells.push(colours.get(c)); }
    if (colours.size > 255) throw new Error(`${name} ${n}: ${colours.size} colours`);
    const b = Buffer.alloc(16);
    b.writeUInt32LE(shades.length); b.writeUInt32LE(all.length, 4); b.writeUInt16LE(p.w, 8); b.writeUInt16LE(Math.round(p.f * 256), 10);
    b.writeUInt8(y0, 12); b.writeUInt8(y1 - y0 + 1, 13); b.writeUInt8(cells.every((c) => c) ? 1 : 0, 14);
    list.push(b); shades.push(0, ...[...colours.keys()].map(word)); for (const c of cells) all.push(c);
  });
  sections[`${name}_planes`] = Buffer.concat(list);
  sections[`${name}_colors`] = words(shades);
  sections[`${name}_cells`] = Buffer.from(all);
}
const assets = path.join(out, '../../../../../../components/zilloscope/assets.py');
const input = JSON.stringify(Object.fromEntries(Object.entries(sections).map(([name, data]) => [name, data.toString('base64')])));
console.log(execFileSync('python3', [assets, 'fighters', path.join(out, 'fighters.zsp')], { input, encoding: 'utf8' }).trim());
