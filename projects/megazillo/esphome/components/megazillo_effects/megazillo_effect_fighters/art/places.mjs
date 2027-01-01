// The planes of the places, painted once: generate.mjs writes them into fighters_places.cpp.
const W = 192, H = 64;
const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);
const byte = (v) => (v <= 0 ? 0 : v >= 255 ? 255 : (v + 0.5) | 0);
const mul = (c, k) => [c[0] * k, c[1] * k, c[2] * k];
const table = Array.from({ length: 256 }, (_, i) => Math.fround(Math.sin((i * Math.PI * 2) / 256)));
const S8 = (a) => { const a0 = Math.floor(a); return table[a0 & 255] + (table[(a0 + 1) & 255] - table[a0 & 255]) * (a - a0); };
const kit = { hash(x, y) { let h = (Math.imul(x | 0, 374761393) + Math.imul(y | 0, 668265263)) | 0; h = Math.imul(h ^ (h >>> 13), 1274126177); return (h ^ (h >>> 16)) >>> 0; } };
const ROAM = 128, GROUND = 60, EDGE = 51;
class Plane {
  constructor(f) { this.f = f; this.w = Math.ceil(W + ROAM * f) + 2; this.d = new Uint8Array(this.w * H * 3); this.a = new Uint8Array(this.w * H); }
  set(x, y, c) { x |= 0; y |= 0; if (x < 0 || y < 0 || x >= this.w || y >= H) return; const k = y * this.w + x; this.a[k] = 1; this.d.set(c.map(byte), k * 3); }
  clear(x, y) { if (x >= 0 && y >= 0 && x < this.w && y < H) this.a[y * this.w + x] = 0; }
  rect(x, y, w, h, c) { for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) this.set(x + i, y + j, typeof c === 'function' ? c(x + i, y + j) : c); return this; }
  disc(cx, cy, r, c) { for (let y = -r; y <= r; y++) for (let x = -r; x <= r; x++) if (x * x + y * y <= r * r) this.set(cx + x, cy + y, typeof c === 'function' ? c(x, y) : c); }
}
const grain = (x, y, n) => (kit.hash(x, y) >>> 8) % n, checker = (x, y) => ((x ^ y) & 1 ? 0.5 : -0.5);
const ladder = (cols, v, x, y) => cols[clamp(Math.floor(v + 0.5 + checker(x, y) * 0.5), 0, cols.length - 1)];   // tones, dithered between two
function harbour() {
  const sky = new Plane(0), cloudy = [new Plane(0.06), new Plane(0.12)], coast = new Plane(0.2), pier = new Plane(0.62), tones_ = [[38, 24, 84], [70, 34, 104], [118, 48, 112], [176, 66, 104], [226, 100, 90], [250, 148, 92], [255, 196, 118]];
  for (let y = 0; y < 36; y++) for (let x = 0; x < sky.w; x++) sky.set(x, y, ladder(tones_, y / 35 * 6.2, x, y)); sky.disc(118, 29, 9, (x, y) => (y > 2 && (y & 1) ? [255, 200, 120] : [255, 240, 176]));
  for (let y = 33; y < EDGE + 1; y++) for (let x = 0; x < sky.w; x++) sky.set(x, y, ladder([[232, 124, 92], [172, 76, 104], [108, 54, 112], [62, 44, 104], [38, 36, 86]], (y - 33) / 17 * 4.4, x, y));
  cloudy.forEach((c, n) => { for (let i = 0; i < 5; i++) { const cx = i * 46 + grain(i, n + 3, 20), cy = 9 + n * 9 + grain(i, n + 9, 4); for (let k = 0; k < 7; k++) { const r = 2 + grain(i * 9 + k, n, 3), X = cx + k * 4 - 12, Y = cy - (k > 1 && k < 5 ? 2 : 0); c.disc(X, Y, r, (x, y) => (y < -r * 0.4 ? [255, 190, 150] : y < r * 0.3 ? [204, 96, 124] : [132, 58, 118])); } } });
  for (let x = 0; x < coast.w; x++) { const h = Math.round(7 + 5 * S8(x * 1.25 + 120) + 2 * S8(x * 3.9) + grain(x >> 1, 4, 2)); for (let y = 35 - h; y < 35; y++) coast.set(x, y, y === 35 - h ? [214, 104, 108] : grain(x, y, 5) ? [88, 40, 92] : [112, 50, 98]); } const lx = 46; for (let y = 10; y < 30; y++) { const w = 2 + (y > 20 ? 1 : 0); for (let x = -w; x <= w; x++) coast.set(lx + x, y, mul((y >> 2) % 3 === 1 ? [190, 62, 72] : [240, 212, 200], x < 0 ? 1 : x < w ? 0.78 : 0.52)); } coast.rect(lx - 4, 9, 9, 1, [60, 30, 70]); coast.rect(lx - 2, 5, 5, 4, [255, 240, 170]); coast.rect(lx - 3, 4, 7, 1, [130, 44, 70]); coast.rect(lx - 1, 2, 3, 2, [130, 44, 70]);
  for (let x = 0; x < pier.w; x++) { pier.set(x, 41, [176, 110, 92]); pier.set(x, 42, [96, 54, 74]); if (x % 3 === 0) pier.rect(x, 43, 1, 2, [70, 38, 66]); } for (let x = 9; x < pier.w; x += 34) { pier.rect(x, 37, 4, 15, (X) => (X === x ? [156, 96, 88] : X === x + 3 ? [52, 28, 56] : [104, 60, 74])); pier.rect(x - 1, 36, 6, 1, [206, 146, 112]); }
  return [sky, cloudy[0], cloudy[1], coast, pier];
}
export const PLACES = { harbour };
