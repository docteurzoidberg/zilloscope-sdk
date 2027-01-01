// Bakes the figures and the places of the fighters effect: node art/generate.mjs, from the component's folder.
// Writes fighters_sprites.h, fighters_sprites.cpp and fighters_planes.cpp. pairs.txt: the poses that follow each other,
// fighter by fighter, as list_pairs.cpp counts them in many matches. A picture is a byte per run of a colour: the
// colour in the low 6 bits (0: nothing there), the length in the high 2 (1 to 3; 0: the next byte is the length).
import fs from 'node:fs';
import path from 'node:path';
import { J, WHO, LIMP, pose_of, mixed, figure } from './figures.mjs';
import { PLACES } from './places.mjs';

const out = path.join(path.dirname(new URL(import.meta.url).pathname), '..');
const SCALE = 0.78;
const poses = Object.keys(J);
const pairs = fs.readFileSync(path.join(out, 'art/pairs.txt'), 'utf8').trim().split('\n').map((p) => p.split(/[ >]/));
const camel = (s) => s.replace(/^./, (c) => c.toUpperCase());
const lines = (list, per = 24) => { const r = []; for (let i = 0; i < list.length; i += per) r.push('    ' + list.slice(i, i + per).join(', ') + ','); return r.join('\n'); };
// As fx::word: red in the low byte.
const word = (c) => '0x' + (((c & 255) << 16) | (c & 0xff00) | (c >> 16)).toString(16).padStart(6, '0');
const note = '// Written by art/generate.mjs: change the drawings there, not here.\n';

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

let cpp = note + '#include "fighters_sprites.h"\n\nnamespace megazillo {\nnamespace fighters {\n\nnamespace {\n', cast = '', total = 0;
WHO.forEach((who, w) => {
  const colours = new Map(), data = [], pictures = [], between = [];
  const colour = (r, g, b) => { const k = (r << 16) | (g << 8) | b; if (!colours.has(k)) colours.set(k, colours.size + 1); return colours.get(k); };
  const bake = (joints, limp) => { const p = cropped(figure(w, joints, pictures.length & 3, SCALE, limp)); pictures.push(`{${data.length}, ${p.w}, ${p.h}, ${p.ox}, ${p.oy}}`); data.push(...encode(p, colour)); };
  for (const name of poses) bake(pose_of(w, name), LIMP.includes(name));
  for (const [, from, to] of pairs.filter((p) => +p[0] === w)) { between.push([poses.indexOf(from) * 256 + poses.indexOf(to), pictures.length]); bake(mixed(pose_of(w, from), pose_of(w, to), 0.5), LIMP.includes(to)); }
  if (colours.size > 63) throw new Error(`${who.name}: ${colours.size} colours`);
  between.sort((a, b) => a[0] - b[0]);
  const id = camel(who.name.toLowerCase());
  cpp += `\nconst uint32_t k${id}Colors[] = {\n${lines([0, ...colours.keys()].map((c) => word(c)), 12)}\n};\n`;
  cpp += `const Sprite k${id}Sprites[] = {\n${lines(pictures, 5)}\n};\nconst Between k${id}Betweens[] = {\n${lines(between.map(([k, n]) => `{${k}, ${n}}`), 10)}\n};\nconst uint8_t k${id}Data[] = {\n${lines(data)}\n};\n`;
  cast += `    {"${who.name}", {${who.hue.join(', ')}}, k${id}Colors, k${id}Sprites, k${id}Betweens, ${between.length}, k${id}Data},\n`; total += data.length + pictures.length * 12 + between.length * 4;
  console.log(who.name, pictures.length, 'pictures', data.length, 'bytes', colours.size, 'colours');
});
cpp += `\n}  // namespace\n\nconst Figure kFigures[kFighters] = {\n${cast}};\n\n}  // namespace fighters\n}  // namespace megazillo\n`;
fs.writeFileSync(path.join(out, 'fighters_sprites.cpp'), cpp);
fs.writeFileSync(path.join(out, 'fighters_sprites.h'), `#pragma once\n${note}// The fighters in pictures: one per pose, and one half way between two poses that follow each other.
#include <cstdint>

#include "../zilloscope_gfx/color.h"

namespace megazillo {
namespace fighters {

enum class Pose : uint8_t {
${poses.map((p) => `  ${p.replace(/([a-z])([A-Z0-9])/g, '$1_$2').toUpperCase()},`).join('\n')}
};
constexpr int kPoses = ${poses.length};
constexpr int kFighters = ${WHO.length};

struct Sprite {
  uint32_t data;     // where its runs begin
  uint8_t w, h;
  int8_t left, top;  // from the anchor, on the ground between the feet, to its top left corner
};
struct Between {
  uint16_t poses;    // from * 256 + to, in rising order
  uint16_t sprite;
};
struct Figure {
  const char *name;
  zilloscope::Rgb hue;
  const uint32_t *colors;
  const Sprite *sprites;
  const Between *betweens;
  uint16_t between_count;
  const uint8_t *data;
};
extern const Figure kFigures[kFighters];

}  // namespace fighters
}  // namespace megazillo
`);

cpp = note + '#include "fighters_planes.h"\n\nnamespace megazillo {\nnamespace fighters {\n\nnamespace {\n'; let tail = '';
for (const [name, make] of Object.entries(PLACES)) {
  const planes = make(), list = [];
  planes.forEach((p, n) => {
    for (let step = 2; new Set(p.a.reduce((l, a, k) => (a ? (l.push((p.d[k * 3] << 16) | (p.d[k * 3 + 1] << 8) | p.d[k * 3 + 2]), l) : l), [])).size > 255; step += 2) p.d = p.d.map((v) => Math.min(255, Math.round(v / step) * step));   // shades nobody can tell apart
    const colours = new Map(); let y0 = 64, y1 = -1;
    for (let y = 0; y < 52; y++) for (let x = 0; x < p.w; x++) if (p.a[y * p.w + x]) { y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
    const cells = [];
    for (let y = y0; y <= y1; y++) for (let x = 0; x < p.w; x++) { const k = y * p.w + x; if (!p.a[k]) { cells.push(0); continue; } const c = (p.d[k * 3] << 16) | (p.d[k * 3 + 1] << 8) | p.d[k * 3 + 2]; if (!colours.has(c)) colours.set(c, colours.size + 1); cells.push(colours.get(c)); }
    if (colours.size > 255) throw new Error(`${name} ${n}: ${colours.size} colours`);
    const id = `k${camel(name)}${n}`, full = cells.every((c) => c);
    cpp += `\nconst uint32_t ${id}Colors[] = {\n${lines([0, ...colours.keys()].map((c) => word(c)), 12)}\n};\nconst uint8_t ${id}Cells[] = {\n${lines(cells)}\n};\n`;
    list.push(`    {${p.w}, ${y0}, ${y1 - y0 + 1}, ${Math.round(p.f * 256)}, ${full}, ${id}Colors, ${id}Cells},`); total += cells.length;
  });
  tail += `\nconst Plane k${camel(name)}Planes[] = {\n${list.join('\n')}\n};\n`;
}
fs.writeFileSync(path.join(out, 'fighters_planes.cpp'), cpp + '\n}  // namespace\n' + tail + '\n}  // namespace fighters\n}  // namespace megazillo\n');
fs.writeFileSync(path.join(out, 'fighters_planes.h'), `#pragma once\n${note}#include "fighters_places.h"\n\nnamespace megazillo {\nnamespace fighters {\n\n${Object.entries(PLACES).map(([name, make]) => `extern const Plane k${camel(name)}Planes[${make().length}];`).join('\n')}\n\n}  // namespace fighters\n}  // namespace megazillo\n`);
console.log('in the flash:', total, 'bytes');
