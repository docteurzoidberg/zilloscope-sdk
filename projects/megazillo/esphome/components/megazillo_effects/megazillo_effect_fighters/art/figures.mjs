// The figures of the fighters: bodies drawn from a skeleton, lit in five tones. Read by generate.mjs, which bakes them into
// fighters_sprites.cpp; nothing here runs on the display.
const table = Array.from({ length: 256 }, (_, i) => Math.fround(Math.sin((i * Math.PI * 2) / 256)));
const S8 = (a) => { const a0 = Math.floor(a); return table[a0 & 255] + (table[(a0 + 1) & 255] - table[a0 & 255]) * (a - a0); };
const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);
const J = {   // hip, chest, head, front and back hand, front and back foot
  idle0: [[-1, -23], [2, -38], [6, -48], [17, -42], [12, -36], [12, 0], [-13, 0]], idle1: [[-1, -22], [2, -36.5], [6, -46], [16, -39], [11, -34], [12, 0], [-13, 0]],
  walk0: [[0, -23], [3, -38], [7, -48], [17, -41], [11, -36], [14, 0], [-12, -1]], walk1: [[0, -24.5], [3, -39.5], [7, -49.5], [16, -42], [12, -37], [6, 0], [-5, -5]],
  walk2: [[0, -23], [3, -38], [7, -48], [16, -41], [12, -36], [-9, -1], [12, 0]], walk3: [[0, -24.5], [3, -39.5], [7, -49.5], [17, -42], [11, -37], [-2, -5], [6, 0]],
  jabA: [[-3, -22], [-2, -37], [2, -46], [3, -38], [13, -40], [12, 0], [-14, 0]], jabB: [[4, -22], [9, -37], [13, -46], [30, -42], [4, -36], [15, 0], [-15, 0]],
  kickA: [[-1, -25], [-4, -40], [-1, -50], [8, -42], [1, -37], [9, -24], [-5, 0]], kickB: [[1, -26], [-9, -38], [-12, -47], [1, -35], [-17, -29], [26, -41], [-3, 0]],
  crouch: [[-4, -13], [2, -27], [7, -36], [16, -30], [11, -25], [11, 0], [-11, 0]], lowB: [[-6, -11], [-8, -26], [-5, -35], [4, -28], [-16, -12], [19, -2], [-9, 0]],
  upA: [[-1, -16], [5, -29], [10, -38], [8, -17], [13, -33], [12, 0], [-12, 0]], upB: [[3, -29], [7, -44], [8, -54], [14, -64], [-3, -33], [8, -12], [-6, -2]],
  thrA: [[-4, -21], [-6, -36], [-2, -45], [-17, -35], [-15, -28], [12, 0], [-15, 0]], thrB: [[5, -20], [11, -34], [16, -43], [30, -36], [29, -31], [17, 0], [-15, 0]],
  guard: [[-4, -21], [-3, -35], [0, -44], [8, -46], [6, -38], [10, 0], [-14, 0]], hurt0: [[-2, -23], [-9, -36], [-15, -43], [4, -35], [-4, -24], [11, 0], [-11, 0]], hurt1: [[-5, -21], [-4, -35], [1, -43], [7, -26], [2, -23], [10, 0], [-14, 0]],
  jump0: [[0, -26], [3, -41], [7, -51], [12, -52], [-8, -48], [6, -5], [-6, -2]], jump1: [[0, -27], [4, -41], [9, -50], [17, -43], [-6, -47], [10, -17], [-7, -15]],
  air0: [[0, -24], [-12, -32], [-20, -37], [-2, -44], [-20, -20], [16, -19], [10, -7]], air1: [[0, -12], [-15, -12], [-25, -12], [-16, -26], [-28, -3], [17, -20], [20, -11]], down: [[2, -8], [-13, -8], [-23, -8], [-4, -5], [-30, -4], [22, -3], [17, -11]],
  dash0: [[1, -20], [9, -33], [15, -42], [16, -30], [-4, -32], [15, -2], [-15, -3]], dash1: [[1, -21], [9, -34], [15, -43], [7, -28], [14, -33], [-3, 0], [7, -5]],
  call: [[-1, -24], [0, -40], [1, -50], [9, -62], [-7, -60], [11, 0], [-12, 0]], slam: [[1, -13], [9, -24], [15, -31], [19, -4], [3, -21], [14, 0], [-13, 0]],
  swingA: [[-4, -21], [-7, -35], [-4, -45], [-19, -46], [-16, -39], [12, 0], [-15, 0]], swingB: [[5, -21], [10, -35], [14, -45], [29, -38], [25, -32], [17, 0], [-15, 0]], whistle: [[-1, -23], [1, -39], [5, -49], [13, -47], [-9, -30], [11, 0], [-12, 0]],
  guardL: [[-5, -12], [-2, -26], [2, -34], [9, -33], [7, -25], [10, 0], [-12, 0]],
  win0: [[0, -25], [0, -41], [2, -51], [9, -36], [-8, -34], [7, 0], [-7, 0]], win1: [[0, -25], [1, -41], [1, -51], [12, -62], [-8, -28], [7, 0], [-7, 0]], win2: [[0, -24], [1, -40], [1, -50], [13, -59], [-8, -27], [7, 0], [-7, 0]],
};
const mixed = (a, b, k) => a.map((p, i) => [p[0] + (b[i][0] - p[0]) * k, p[1] + (b[i][1] - p[1]) * k]);
const RAMP = {   // dark to light, the shadows colder than the lights
  skin: [[116, 50, 58], [176, 92, 76], [226, 144, 104], [250, 190, 142], [255, 226, 190]], dusk: [[56, 24, 34], [100, 48, 42], [150, 80, 56], [194, 116, 76], [238, 170, 120]],
  yellow: [[126, 52, 18], [190, 100, 12], [240, 160, 22], [255, 208, 58], [255, 242, 150]], navy: [[14, 16, 54], [24, 34, 90], [40, 60, 134], [68, 100, 182], [124, 162, 226]], hair: [[6, 32, 58], [8, 66, 92], [16, 112, 132], [56, 172, 174], [160, 236, 220]],
  white: [[88, 90, 134], [142, 148, 186], [200, 206, 226], [236, 240, 248], [255, 255, 255]], hide: [[62, 24, 22], [108, 50, 26], [156, 84, 36], [198, 122, 58], [234, 170, 98]], copper: [[100, 28, 26], [166, 62, 32], [226, 110, 44], [255, 168, 84], [255, 232, 170]],
  coal: [[18, 16, 32], [34, 34, 54], [56, 56, 80], [86, 88, 114], [132, 136, 160]], ash: [[78, 70, 84], [124, 116, 128], [172, 166, 174], [212, 208, 212], [244, 242, 240]],
};
Object.assign(RAMP, {
  oxide: [[46, 14, 28], [84, 24, 36], [128, 42, 44], [174, 72, 56], [218, 124, 88]], canvas: [[52, 58, 60], [88, 98, 90], [134, 144, 122], [184, 190, 158], [230, 232, 204]], glass: [[6, 26, 48], [10, 56, 84], [24, 108, 134], [92, 190, 200], [214, 255, 250]],
  leaf: [[12, 42, 40], [22, 78, 54], [46, 124, 62], [104, 174, 74], [184, 222, 120]], straw: [[112, 66, 30], [166, 110, 44], [216, 166, 70], [244, 210, 118], [255, 242, 184]], orange: [[108, 30, 30], [168, 54, 24], [226, 92, 24], [255, 146, 54], [255, 206, 132]],
  red: [[90, 10, 40], [146, 20, 46], [206, 42, 50], [246, 92, 70], [255, 170, 130]], plum: [[36, 14, 58], [68, 26, 96], [110, 46, 138], [162, 84, 184], [216, 148, 226]], cream: [[112, 78, 92], [170, 130, 124], [220, 186, 158], [246, 226, 194], [255, 250, 232]], rose: [[104, 24, 72], [160, 40, 96], [214, 76, 124], [246, 134, 160], [255, 200, 206]],
});
const LIGHT = [-0.38, -0.68, 0.62];
class Body {
  constructor(S) { this.S = S; this.shapes = []; this.n = 0; this.dots = []; }
  part() { this.n++; return this; }
  add(box, ramp, test) { this.shapes.push({ box, ramp, test, n: this.n }); return this; }
  limb(a, b, r0, r1, bulge, ramp, bias = 0, at = 0.35) {   // a muscle: fuller at "at"
    const dx = b[0] - a[0], dy = b[1] - a[1], q = dx * dx + dy * dy || 1, R = Math.max(r0, r1) + bulge;
    return this.add([Math.min(a[0], b[0]) - R, Math.min(a[1], b[1]) - R, Math.max(a[0], b[0]) + R, Math.max(a[1], b[1]) + R], ramp, (x, y) => {
      const h = clamp(((x - a[0]) * dx + (y - a[1]) * dy) / q, 0, 1), r = r0 + (r1 - r0) * h + bulge * Math.max(0, 1 - ((h - at) / 0.42) ** 2), u = (x - a[0] - dx * h) / r, v = (y - a[1] - dy * h) / r, n = u * u + v * v;
      return n > 1 ? -1 : lit(u, v, Math.sqrt(1 - n), bias); });
  }
  ball(c, rx, ry, ramp, bias = 0, up = [0, -1]) {
    const R = Math.max(rx, ry); return this.add([c[0] - R, c[1] - R, c[0] + R, c[1] + R], ramp, (x, y) => { const X = x - c[0], Y = y - c[1], u = (X * -up[1] + Y * up[0]) / rx, v = -(X * up[0] + Y * up[1]) / ry, n = u * u + v * v; return n > 1 ? -1 : lit((X / R), (Y / R), Math.sqrt(Math.max(0, 1 - n)), bias); });
  }
  poly(pts, ramp, shade) {   // cloth; shade(x, y): its tone 0..4
    const xs = pts.map((p) => p[0]), ys = pts.map((p) => p[1]); return this.add([Math.min(...xs), Math.min(...ys), Math.max(...xs), Math.max(...ys)], ramp, (x, y) => { let inside = false; for (let i = 0, j = pts.length - 1; i < pts.length; j = i++) { const [ax, ay] = pts[i], [bx, by] = pts[j]; if ((ay > y) !== (by > y) && x < (bx - ax) * (y - ay) / (by - ay) + ax) inside = !inside; } return inside ? clamp(shade(x, y), 0, 4) : -1; });
  }
  dot(at, dx, dy, w, h, c) { this.dots.push([at, dx, dy, w, h, c]); return this; }   // whole pixels from the pixel of a joint
  bake() {
    const S = this.S, B = this.shapes.map((s) => s.box), ox = Math.floor(Math.min(...B.map((b) => b[0])) * S) - 2, oy = Math.floor(Math.min(...B.map((b) => b[1])) * S) - 2, w = Math.ceil(Math.max(...B.map((b) => b[2])) * S) + 3 - ox, h = Math.ceil(Math.max(...B.map((b) => b[3])) * S) + 3 - oy, N = 3;
    const who = new Int16Array(w * h * N * N).fill(-1), tone = new Float32Array(w * h * N * N);
    this.shapes.forEach((s, id) => { const x0 = Math.max(0, Math.floor((s.box[0] * S - ox) * N)), x1 = Math.min(w * N, Math.ceil((s.box[2] * S - ox) * N)), y0 = Math.max(0, Math.floor((s.box[1] * S - oy) * N)), y1 = Math.min(h * N, Math.ceil((s.box[3] * S - oy) * N)); for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) { const v = s.test((ox + (x + 0.5) / N) / S, (oy + (y + 0.5) / N) / S); if (v >= 0) { who[y * w * N + x] = id; tone[y * w * N + x] = v; } } });
    const own = new Int16Array(w * h).fill(-1), level = new Uint8Array(w * h), d = new Uint8Array(w * h * 3), a = new Uint8Array(w * h);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const count = new Map(); let seen = 0; for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) { const k = (y * N + j) * w * N + x * N + i, id = who[k]; if (id < 0) continue; seen++; const c = count.get(id) || [0, 0]; c[0]++; c[1] += tone[k]; count.set(id, c); } if (seen < 4) continue; let best = -1, n = 0, sum = 0; for (const [id, c] of count) if (c[0] > n || (c[0] === n && id > best)) { best = id; n = c[0]; sum = c[1]; } own[y * w + x] = best; level[y * w + x] = clamp(Math.round(sum / n), 0, 4); }
    const part = (x, y) => (x < 0 || y < 0 || x >= w || y >= h || own[y * w + x] < 0 ? -1 : this.shapes[own[y * w + x]].n);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const k = y * w + x, me = part(x, y), near = Math.max(part(x - 1, y), part(x + 1, y), part(x, y - 1), part(x, y + 1)); if (me < 0) { if (near >= 0) { a[k] = 1; d.set([20, 9, 30], k * 3); } continue; } a[k] = 1; d.set(this.shapes[own[k]].ramp[near > me ? Math.max(0, level[k] - 2) : level[k]], k * 3); }
    for (const [at, dx, dy, dw, dh, c] of this.dots) for (let j = 0; j < dh; j++) for (let i = 0; i < dw; i++) { const x = Math.round(at[0] * S) + dx + i - ox, y = Math.round(at[1] * S) + dy + j - oy; if (x >= 0 && y >= 0 && x < w && y < h && a[y * w + x]) d.set(c, (y * w + x) * 3); }
    return { w, h, d, a, ox, oy };
  }
}
const lit = (u, v, n, bias) => clamp((u * LIGHT[0] + v * LIGHT[1] + n * LIGHT[2] + 0.42) / 1.4 * 4.6 + bias, 0, 4);
function joint(a, b, l0, l1, bend) { let dx = b[0] - a[0], dy = b[1] - a[1], d = Math.sqrt(dx * dx + dy * dy) || 1; const q = Math.min(d, l0 + l1 - 0.01), m = (l0 * l0 - l1 * l1 + q * q) / (2 * q), h = Math.sqrt(Math.max(0, l0 * l0 - m * m)); dx /= d; dy /= d; return [a[0] + dx * m - dy * h * bend, a[1] + dy * m + dx * h * bend]; }
const WHO = [{ name: 'SQUALL', hue: [255, 214, 64] }, { name: 'KILN', hue: [255, 132, 60] },
  { name: 'BRINE', hue: [120, 226, 220] }, { name: 'THISTLE', hue: [176, 226, 100] }, { name: 'VOLTA', hue: [255, 150, 70] }, { name: 'MOTH', hue: [220, 160, 250] }];
const WHITE = [255, 255, 255];
// Four more on one common build: widths, colours, a head, what hangs behind and in front.
const DARK = [26, 14, 44];
const CAST = [
  { // Brine: a deep-sea diver, brass helmet, lead boots, an air hose that trails
    sh: 4.6, sb: -5.4, hips: 2.8, arm: [4.4, 3.6, 0.5], leg: [5.2, 4, 0.3], torso: [7.4, 5.8], foot: 3.4, hand: 3.7, ramp: { upper: 'canvas', fore: 'canvas', cuff: 'copper', hand: 'oxide', torso: 'canvas', hips: 'canvas', thigh: 'canvas', shin: 'canvas', boot: 'coal' },
    behind(b, c) { let q = c.at(c.head, -5, 1); for (let i = 0; i < 5; i++) { const r = [q[0] - 3.6, q[1] + 1.2 + i * 1.5 + c.sway(i) * 0.5]; b.limb(q, r, 1.5, 1.5, 0, RAMP.oxide, i & 1 ? 0.6 : -0.4); q = r; } },
    front(b, c) { b.part().limb(c.on(c.hip, -5, 3), c.on(c.hip, 5.8, 3), 1.8, 1.8, 0, RAMP.hide, -0.5); for (const f of [-2, 2, 5]) b.dot(c.on(c.hip, f, 3), 0, 0, 2, 2, [150, 150, 176]); b.part().limb(c.on(c.chest, -5.5, 4), c.on(c.chest, 5.5, 4), 2.6, 2.6, 0, RAMP.copper, -0.2); },
    top(b, c) { b.part().ball(c.at(c.head, 0, 0.6), 6.9, 7, RAMP.copper, -0.45, c.up); b.part().ball(c.at(c.head, 3.2, 0), 3.5, 3.8, RAMP.glass, c.limp ? -1.4 : -0.2, c.up); b.dot(c.at(c.head, 3, 1.4), 0, 0, 1, 1, WHITE); b.dot(c.at(c.head, 0, 7), 0, 0, 2, 1, [255, 232, 170]); } },
  { // Thistle: an old gardener, a hat wider than the shoulders, a long coat, a scarf of leaves
    sh: 3, sb: -3.6, hips: 2, arm: [3, 2.4, 0.3], leg: [3.6, 2.7, 0.4], torso: [5, 4.2], foot: 2.7, hand: 2.9, ramp: { upper: 'leaf', fore: 'leaf', cuff: 'rose', hand: 'hide', torso: 'leaf', hips: 'leaf', thigh: 'hide', shin: 'hide', boot: 'rose' },
    behind(b, c) { const s = c.on(c.chest, -3, 3); let q = s; for (let i = 0; i < 4; i++) { const r = [q[0] - 4, q[1] + 1.4 + i * 1.3 + c.sway(i) * 0.6]; b.limb(q, r, 1.1, 1, 0, RAMP.leaf, 0.4); b.ball([r[0], r[1] + (i & 1 ? -2 : 2)], 2, 1.3, i === 3 ? RAMP.rose : RAMP.leaf, 1); q = r; }
      b.part().poly([c.on(c.hip, -4, 3), c.on(c.hip, 1, 2), [c.hip[0] - 3, c.hip[1] + 15], [c.hip[0] - 12 + c.sway(1), c.hip[1] + 14 + c.sway(2) * 0.4]], RAMP.leaf, (x) => 1.3 + 0.7 * S8(x * 26)); },
    front(b, c) { b.part().poly([c.on(c.hip, -4, 2), c.on(c.hip, 4.4, 2), [c.hip[0] + 5 + c.sway(1) * 0.4, c.hip[1] + 10], [c.hip[0] - 8 + c.sway(2) * 0.4, c.hip[1] + 11]], RAMP.leaf, (x, y) => 2.7 + 0.8 * S8(x * 30) - (y - c.hip[1]) * 0.07); b.part().limb(c.on(c.hip, -4, 3), c.on(c.hip, 4.4, 3), 1.3, 1.3, 0, RAMP.straw); b.part().limb(c.on(c.chest, -3.6, 4), c.on(c.chest, 3.8, 3), 2, 1.8, 0, RAMP.rose); },
    top(b, c) { b.part().ball(c.at(c.head, -3.6, -1.6), 2.5, 2.5, RAMP.ash, 0, c.up); b.part().ball(c.at(c.head, 0.9, -0.8), 4, 4.5, RAMP.skin, 0.2, c.up); b.ball(c.at(c.head, 4.6, -1), 1.2, 1, RAMP.skin, 0.6, c.up); b.dot(c.at(c.head, 3, 0), 0, 0, 1, 1, DARK); b.dot(c.at(c.head, 3, -3.4), 0, 0, 2, 1, [170, 60, 62]);
      b.part().ball(c.at(c.head, -0.4, 4), 4.6, 4, RAMP.straw, 0.1, c.up); b.limb(c.at(c.head, -4, 3.4), c.at(c.head, 4, 3.4), 1, 1, 0, RAMP.rose); b.part().limb(c.at(c.head, -9.6, 1.8), c.at(c.head, 9.2, 2.8), 1.1, 1.1, 0.9, RAMP.straw, 0.2, 0.5); } },
  { // Volta: keeps the trams running, a flame of hair, goggles, insulating gauntlets
    sh: 3.8, sb: -4.2, hips: 2.3, arm: [3.4, 2.7, 0.9], leg: [4.3, 3.1, 0.8], torso: [5.8, 4.2], foot: 2.8, hand: 3.9, ramp: { upper: 'cream', fore: 'skin', cuff: 'coal', hand: 'coal', torso: 'cream', hips: 'orange', thigh: 'orange', shin: 'orange', boot: 'coal' },
    behind(b, c) { const s = c.on(c.hip, -3, 2); b.part().poly([s, [s[0] - 9, s[1] + 2 + c.sway(1)], [s[0] - 12, s[1] + 7 + c.sway(2)], [s[0] - 5, s[1] + 8 + c.sway(1)], c.on(c.hip, 0, -1)], RAMP.orange, (x) => 2 + S8(x * 30)); },
    front(b, c) { b.part().limb(c.on(c.hip, -4, 3.4), c.on(c.hip, 4.6, 3.4), 2, 2, 0, RAMP.orange, 0.3); b.part().limb(c.on(c.chest, -3, 4), c.on(c.hip, -2, 3), 0.9, 0.9, 0, RAMP.coal); b.part().limb(c.on(c.chest, 3.6, 3), c.on(c.hip, 3.4, 3), 0.9, 0.9, 0, RAMP.coal); b.dot(c.on(c.hip, 3.6, 3), 0, 0, 2, 2, [120, 230, 255]); },
    top(b, c) { b.part().ball(c.at(c.head, 0.9, -0.5), 4.3, 4.8, RAMP.skin, 0.5, c.up); b.ball(c.at(c.head, 2.4, -3.2), 2.3, 2, RAMP.skin, 0.2, c.up); b.part(); for (const [f, u, l, k] of [[-3.6, 0, 7, -0.6], [-3, 2, 8, 0], [-1, 3.6, 8.4, 0.5], [1.4, 4, 7, 0.9]]) { const a = c.at(c.head, f, u); b.limb(a, [a[0] + (c.limp ? -2 : -4 + f * 0.4), a[1] - l + c.sway(f) * 0.35], 2.7, 0.8, 0, RAMP.red, k); } b.ball(c.at(c.head, -1.4, 2.4), 4.5, 3, RAMP.red, 0.3, c.up); b.part().limb(c.at(c.head, -3.8, 0.4), c.at(c.head, 3.8, 0.4), 1.2, 1.6, 0, RAMP.coal, 0.3); b.dot(c.at(c.head, 3.2, 0.5), 0, 0, 2, 1, [150, 240, 255]); b.dot(c.at(c.head, 3, -3.6), 0, 0, 2, 1, WHITE); } },
  { // Moth: a dancer of the night, feathered antennae, a cape like two wings
    sh: 3, sb: -3.4, hips: 2, arm: [2.9, 2.2, 0.4], leg: [3.7, 2.5, 0.7], torso: [4.8, 3.3], foot: 2.2, hand: 2.6, ramp: { upper: 'plum', fore: 'plum', cuff: 'cream', hand: 'cream', torso: 'plum', hips: 'plum', thigh: 'plum', shin: 'cream', boot: 'plum' },
    behind(b, c) {   // two wings: a dark edge, a pale inside with its veins, an eye on each
      const s = c.on(c.chest, -1.5, 3), w = c.sway(1), v = c.sway(2), grow = (pts, k) => { const X = pts.reduce((a, q) => a + q[0], 0) / pts.length, Y = pts.reduce((a, q) => a + q[1], 0) / pts.length; return pts.map(([x, y]) => [X + (x - X) * k, Y + (y - Y) * k]); };
      const low = [[s[0] + 1, s[1] + 5], [s[0] - 10, s[1] + 9], [s[0] - 17 + v, s[1] + 17], [s[0] - 15 + w, s[1] + 25], [s[0] - 9, s[1] + 24 + v], [s[0] - 6, s[1] + 29 + w], [s[0] - 1, s[1] + 20]], high = [[s[0] + 2, s[1] - 1], [s[0] - 9, s[1] - 7 + w * 0.6], [s[0] - 23, s[1] - 9 + w], [s[0] - 22 + v * 0.5, s[1] - 1 + w], [s[0] - 19, s[1] + 7 + v], [s[0] - 10, s[1] + 12]];
      for (const [pts, e, r] of [[low, [s[0] - 10 + v * 0.5, s[1] + 18], 2.6], [high, [s[0] - 15, s[1] - 0.5 + w * 0.7], 3]]) { b.part().poly(pts, RAMP.plum, () => 1.2); b.poly(grow(pts, 0.8), RAMP.rose, (x, y) => 2.6 + 1.1 * S8(Math.atan2(y - s[1], x - s[0]) * 410)); b.ball(e, r, r, RAMP.cream, 0.8); b.ball(e, r * 0.5, r * 0.5, RAMP.plum, -1); }
    },
    front(b, c) { b.part().limb(c.on(c.chest, -3.4, 4.4), c.on(c.chest, 3.6, 4), 2.2, 2, 0, RAMP.cream, 0.4); b.part().limb(c.on(c.hip, -3.2, 3), c.on(c.hip, 3.6, 3), 1.3, 1.3, 0, RAMP.rose, 0.3); },
    top(b, c) { b.part().ball(c.at(c.head, 0.6, -0.3), 4.2, 4.9, RAMP.cream, 0.5, c.up); b.part().ball(c.at(c.head, -1.6, 1.4), 4.5, 4.6, RAMP.plum, 0.2, c.up); b.part(); for (const f of [-0.5, 2]) { const a = c.at(c.head, f, 4.4), m = [a[0] - 2 + f, a[1] - 5], e = [a[0] - 6 + f + c.sway(f) * 0.5, a[1] - 8]; b.limb(a, m, 0.9, 1.3, 0, RAMP.cream, 0.4); b.limb(m, e, 1.5, 0.7, 0, RAMP.cream, 0.6); } b.dot(c.at(c.head, 3, -0.4), 0, 0, 1, 2, c.limp ? [110, 46, 138] : [226, 50, 120]); } },
];
function common(spec, pose, wind, S, limp) {
  const [hip, chest, head, hf, hb, ff, fb] = pose, b = new Body(S), un = Math.hypot(head[0] - chest[0], head[1] - chest[1]) || 1, up = [(head[0] - chest[0]) / un, (head[1] - chest[1]) / un], bn = Math.hypot(chest[0] - hip[0], chest[1] - hip[1]) || 1, sp = [(chest[0] - hip[0]) / bn, (chest[1] - hip[1]) / bn];
  const c = { hip, chest, head, up, limp, at: (o, f, u) => [o[0] - up[1] * f + up[0] * u, o[1] + up[0] * f + up[1] * u], on: (o, f, u) => [o[0] - sp[1] * f + sp[0] * u, o[1] + sp[0] * f + sp[1] * u], sway: (i) => 2.2 * S8(wind * 64 + i * 46) }, R = (k) => RAMP[spec.ramp[k]];
  const arm = (s, h, k) => { const e = joint(s, h, 10.3, 10.3, 1), g = (t) => [e[0] + (h[0] - e[0]) * t, e[1] + (h[1] - e[1]) * t], [r0, r1, m] = spec.arm; b.part().limb(s, e, r0, r1, m, R('upper'), k, 0.3); b.limb(e, g(0.8), r1, r1 * 0.85, m * 0.6, R('fore'), k); b.part().limb(g(0.55), g(0.85), r1 + 0.3, r1 + 0.5, 0, R('cuff'), k); b.part().ball(h, spec.hand, spec.hand * 0.94, R('hand'), k + 0.4); };
  const leg = (h, f, k) => { const an = [f[0] - 0.5, f[1] - 3.2], kn = joint(h, an, 12.5, 12.5, -1), [r0, r1, m] = spec.leg, r = spec.foot, mid = [kn[0] + (an[0] - kn[0]) * 0.55, kn[1] + (an[1] - kn[1]) * 0.55]; b.part().limb(h, kn, r0, r1, m, R('thigh'), k); b.limb(kn, an, r1, r1 * 0.8, m * 0.8, R('shin'), k, 0.3); b.part().limb(mid, an, r1 + 0.3, r, 0, R('boot'), k); const dx = f[0] - kn[0], dy = f[1] - kn[1], n = Math.hypot(dx, dy) || 1, flat = f[1] > -4 && !limp, t = flat ? [1, 0.1] : [dy / n * 0.8 + 0.2 * dx / n, -dx / n * 0.8 + 0.2 * dy / n], o = flat ? [f[0] - 1.5, Math.min(f[1], 0) - r] : f; b.limb(o, [o[0] + t[0] * 5.2, o[1] + t[1] * 5.2], r, r * 0.78, 0, R('boot'), k - 0.3); };
  b.part(); spec.behind(b, c); arm(c.on(chest, spec.sb, -0.4), hb, -1.1); leg(c.on(hip, -spec.hips, 0), fb, -1.1);
  b.part().limb(c.on(chest, 0.2, -0.5), c.on(hip, 0, 1.5), spec.torso[0], spec.torso[1], 0, R('torso'), 0.1); b.part().ball(hip, spec.torso[1] + 0.5, spec.torso[1] - 0.2, R('hips'), 0.1, sp);
  leg(c.on(hip, spec.hips, 0), ff, 0.1); spec.front(b, c); b.part().limb(c.on(chest, 1, 3), c.at(head, -0.2, -4), 2, 2, 0, spec === CAST[0] ? RAMP.copper : RAMP.skin, -1); spec.top(b, c); arm(c.on(chest, spec.sh, -0.4), hf, 0.2); return b.bake();
}
function figure(who, pose, wind, S, limp) {
  if (who > 1) return common(CAST[who - 2], pose, wind, S, limp);
  const [hip, chest, head, hf, hb, ff, fb] = pose, b = new Body(S), R = RAMP, un = Math.hypot(head[0] - chest[0], head[1] - chest[1]) || 1, up = [(head[0] - chest[0]) / un, (head[1] - chest[1]) / un], at = (o, f, u) => [o[0] - up[1] * f + up[0] * u, o[1] + up[0] * f + up[1] * u];
  const bn = Math.hypot(chest[0] - hip[0], chest[1] - hip[1]) || 1, spine = [(chest[0] - hip[0]) / bn, (chest[1] - hip[1]) / bn], on = (o, f, u) => [o[0] - spine[1] * f + spine[0] * u, o[1] + spine[0] * f + spine[1] * u], sway = (i) => 2.2 * S8(wind * 64 + i * 46);
  const foot = (f, knee, r, ramp, bias) => { const dx = f[0] - knee[0], dy = f[1] - knee[1], n = Math.hypot(dx, dy) || 1, flat = f[1] > -4 && !limp, t = flat ? [1, 0.1] : [dy / n * 0.8 + 0.2 * dx / n, -dx / n * 0.8 + 0.2 * dy / n], o = flat ? [f[0] - 1.5, Math.min(f[1], 0) - r] : f; b.limb(o, [o[0] + t[0] * 5.4, o[1] + t[1] * 5.4], r, r * 0.78, 0, ramp, bias); };
  if (who === 0) {   // Squall: a storm sailor, cropped oilskin, long braid
    const sF = on(chest, 3.4, -0.5), sB = on(chest, -3.8, -0.5), hF = on(hip, 2.2, 0), hB = on(hip, -2.2, 0);
    const leg = (h, f, k) => { const an = [f[0] - 0.5, f[1] - 3], kn = joint(h, an, 12.6, 12.6, -1), mid = [kn[0] + (an[0] - kn[0]) * 0.45, kn[1] + (an[1] - kn[1]) * 0.45]; b.part().limb(h, kn, 4.3, 3, 0.9, R.navy, k); b.limb(kn, an, 2.9, 2.2, 0.9, R.navy, k, 0.3); b.part().limb(mid, an, 3.3, 2.7, 0, R.yellow, k); foot(f, kn, 2.5, R.yellow, k - 0.4); b.part().limb(kn, [kn[0] + 0.1, kn[1] + 0.1], 2.5, 2.5, 0, R.white, k - 0.5); };
    const arm = (s, h, k) => { const e = joint(s, h, 10.2, 10.2, 1); b.part().limb(s, e, 3.3, 2.6, 0.7, R.yellow, k, 0.25); b.limb(e, [e[0] + (h[0] - e[0]) * 0.35, e[1] + (h[1] - e[1]) * 0.35], 2.9, 2.9, 0, R.yellow, k); b.limb([e[0] + (h[0] - e[0]) * 0.4, e[1] + (h[1] - e[1]) * 0.4], h, 2, 1.8, 0.3, R.skin, k); b.part().ball(h, 2.9, 2.7, R.hair, k + 0.5); };
    arm(sB, hb, -1.1); leg(hB, fb, -1.1);
    const tip = [at(head, -4, 2)]; for (let i = 1; i < 5; i++) tip.push([tip[i - 1][0] - 4.4 + i * 0.4, tip[i - 1][1] + (limp ? 0.6 : 1.1 + i * 0.5) + sway(i) * 0.5]); b.part(); for (let i = 0; i < 4; i++) b.limb(tip[i], tip[i + 1], 2.3 - i * 0.25, 2 - i * 0.25, 0, R.hair, i & 1 ? 0.5 : -0.3); b.ball(tip[4], 1.6, 1.6, R.yellow);
    const s0 = on(hip, -3.5, 2); b.part().poly([s0, [s0[0] - 8, s0[1] + 3 + sway(1)], [s0[0] - 13, s0[1] + 8 + sway(2)], [s0[0] - 6, s0[1] + 7 + sway(1)], on(hip, -2, -1)], R.white, (x) => 2.4 + S8(x * 30 + wind * 64));
    b.part().limb(on(chest, 0.4, 0), on(hip, 0, 2), 5.1, 3.6, 0, R.navy); b.ball(on(hip, 0, 0), 4.5, 3.9, R.navy, 0, spine); b.part().limb(on(hip, -3.3, 3.2), on(hip, 3.6, 3.2), 1.7, 1.7, 0, R.white, -0.2);
    leg(hF, ff, 0.1);
    b.part().poly([on(chest, -5.6, 4), on(chest, 2.2, 4.6), on(chest, 0.6, -3), on(chest, 0.2, -8), on(chest, -7 + sway(3) * 0.3, -9)], R.yellow, (x, y) => 2.9 + (chest[0] - x) * 0.16 - (y - chest[1]) * 0.13); b.part().poly([on(chest, 4, 4), on(chest, 6, 2), on(chest, 6.2, -7), on(chest, 4, -6)], R.yellow, () => 2); b.part().limb(on(chest, -3, 5), on(chest, 3.4, 4.4), 1.7, 1.6, 0, R.white);
    b.part().limb(on(chest, 1, 3), at(head, -0.4, -4), 2, 2, 0, R.skin, -1); b.part().ball(at(head, 0.9, -0.4), 4.3, 5, R.skin, 0.5, up); b.ball(at(head, 2.4, -3.2), 2.2, 2, R.skin, 0.2, up);
    b.part().ball(at(head, -1.7, 1.9), 4.9, 4.5, R.hair, 0.1, up); b.limb(at(head, -3.6, 1), at(head, -2.6, -3), 2, 1.3, 0, R.hair); b.limb(at(head, 0, 4.6), at(head, 4.4, 2.6), 1.9, 1.1, 0, R.hair, 0.5);
    const e = at(head, 3.4, -0.2); b.dot(e, 0, 0, 1, limp ? 1 : 2, [26, 14, 44]); if (!limp) b.dot(e, -1, 0, 1, 1, [255, 255, 255]); b.dot(at(head, 3.4, -3.4), 0, 0, 1, 1, [170, 60, 62]);
    arm(sF, hf, 0.2);
  } else {   // Kiln: a glass smith, bare arms, apron, copper gauntlets full of embers
    const sF = on(chest, 5, -0.5), sB = on(chest, -6, 0), hF = on(hip, 2.8, 0), hB = on(hip, -2.8, 0);
    const leg = (h, f, k) => { const an = [f[0] - 0.5, f[1] - 3.4], kn = joint(h, an, 12.2, 12.2, -1), mid = [kn[0] + (an[0] - kn[0]) * 0.5, kn[1] + (an[1] - kn[1]) * 0.5]; b.part().limb(h, kn, 5.4, 4, 0.9, R.coal, k + 0.3); b.limb(kn, an, 4, 3.3, 0.6, R.coal, k + 0.3, 0.3); b.part().limb(mid, an, 3.8, 3.4, 0, R.hide, k); foot(f, kn, 3.1, R.hide, k - 0.3); };
    const arm = (s, h, k) => { const e = joint(s, h, 10.6, 10.4, 1), g = (t) => [e[0] + (h[0] - e[0]) * t, e[1] + (h[1] - e[1]) * t]; b.part().ball(s, 4.9, 4.7, R.dusk, k + 0.3); b.limb(s, e, 4.1, 3.3, 1.1, R.dusk, k, 0.5); b.limb(e, g(0.5), 3.3, 3, 0.6, R.dusk, k); b.part().limb(g(0.38), g(0.85), 3.7, 4, 0, R.copper, k); b.part().ball(h, 4.3, 4, R.copper, k + 0.2); const m = g(0.6); b.dot(m, 0, 0, 1, 1, [255, 240, 150]); b.dot(m, -1, 1, 1, 1, [255, 150, 30]); b.dot(h, -1, 1, 3, 1, k < -0.5 ? [100, 28, 26] : [166, 62, 32]); };
    arm(sB, hb, -1.1); leg(hB, fb, -1.1);
    b.part().limb(on(chest, 0, -1), on(hip, 0, 1), 7.9, 5.4, 0.3, R.dusk, 0, 0.1); b.ball(on(hip, 0, 0), 5.4, 4.6, R.coal, 0.2, spine); b.part().ball(on(chest, 2.4, 0), 4.9, 3.7, R.dusk, 0.5, spine);
    leg(hF, ff, 0.1);
    const lap = [hip[0] + 4 + sway(1) * 0.5, hip[1] + 11]; b.part().poly([on(chest, 0.4, -2.6), on(chest, 6.6, -2.8), on(hip, 6, 2), [lap[0] + 4, lap[1]], [lap[0] - 7, lap[1] - 0.5], on(hip, -2.5, 2)], R.oxide, (x, y) => 2.7 - (x - chest[0]) * 0.1 + (y - chest[1]) * -0.02 + 0.6 * S8(x * 22)); b.part().limb(on(hip, -5, 3), on(hip, 5.8, 3), 1.4, 1.4, 0, R.hide, -1.4); b.dot(on(hip, 4.4, 3), 0, 0, 2, 2, [255, 214, 120]); b.part().limb(on(chest, -4, 5), on(chest, 1.6, -3), 1, 1, 0, R.oxide, 0.4);
    b.part().limb(on(chest, 1, 4), at(head, 0, -3), 3.6, 3.2, 0, R.dusk, -0.8); b.part().ball(at(head, 0, 0.6), 4.7, 4.9, R.dusk, 0.5, up); b.part().ball(at(head, -2.9, -0.6), 1.3, 1.6, R.dusk, 0.2, up);
    b.part().ball(at(head, 2, -3.4), 3.7, 2.9, R.ash, 0, up); b.limb(at(head, 2.4, -4), at(head, 3.4, -7.4), 2.3, 1, 0, R.ash, -0.3); b.limb(at(head, -2, -2), at(head, 0.5, -4), 1.1, 1.8, 0, R.ash, -0.5);
    const e = at(head, 3.2, 0.7); b.dot(e, -1, -1, 3, 1, [124, 116, 128]); b.dot(e, 0, 0, 1, 1, limp ? [56, 24, 34] : [255, 210, 90]);
    arm(sF, hf, 0.2);
  }
  return b.bake();
}
// Brine guards with the head: other joints under the same name.
const OWN = { 2: { guard: [[-5, -20], [3, -31], [12, -36], [6, -27], [2, -23], [10, 0], [-15, 0]], guardL: [[-6, -12], [3, -22], [12, -25], [6, -15], [2, -13], [10, 0], [-13, 0]] } };
const pose_of = (who, name) => (OWN[who] && OWN[who][name]) || J[name];
const LIMP = ['hurt0', 'air0', 'air1', 'down'];
export { J, WHO, LIMP, pose_of, mixed, figure };
