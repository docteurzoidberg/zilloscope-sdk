#include "../zilloscope_fx/hot.h"

#include "fighters_moves.h"

#include <cmath>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/fx.h"
#include "fighters_match.h"

namespace megazillo {
namespace fighters {

using namespace zilloscope;
using fx::pen::round;

namespace {

constexpr Rgb kWhite{255, 255, 255}, kInk{20, 9, 30};

// A point of light at the nearest pixel, k from 0 to 1.
void spark(Pen &pen, float x, float y, Rgb c, float k) {
  if (k > 0)
    pen.add(round(x), round(y), c, fx::part256(k));
}

// Squall throws a whirl of water, Kiln a ball of embers.
void whirl(Pen &pen, float x, float y, int way, uint64_t now) {
  pen.glow(x, y, 13, {20, 90, 170}, 0.8f);
  const float turn = angle(now, 560), wave = angle(now, 300);
  for (int arm = 0; arm < 3; arm++)
    for (int i = 0; i < 20; i++) {
      const float a = float(arm * 85 + i * 11) - turn, r = float(i) * 0.42f;
      spark(pen, x + fx::cowave(a) * r * 0.75f, y + fx::wave(a) * r, i < 6 ? kWhite : i < 13 ? Rgb(130, 230, 255) : Rgb(40, 130, 220), 1);
    }
  for (int i = 1; i < 9; i++)
    spark(pen, x - float(way) * (6 + float(i) * 2.5f), y + (2 + float(i) * 0.5f) * fx::wave(wave + float(i * 70)), {110, 200, 255}, 1 - float(i) / 9);
}
void embers(Pen &pen, float x, float y, int way, uint64_t now) {
  pen.glow(x, y, 14, {210, 70, 6}, 0.95f);
  const float wave = angle(now, 420);
  for (int i = 9; i >= 0; i--)
    pen.disc(x - float(way * i * 2), y + (0.3f + float(i) * 0.3f) * fx::wave(wave - float(i * 46)), 4.4f * (1 - float(i) * 0.1f),
             i < 2 ? Rgb(255, 250, 200) : i < 5 ? Rgb(255, 196, 60) : Rgb(240, 96, 24));
  pen.disc(x + float(way), y, 2.4f, kWhite);
}

float fading(float v) { return fx::clamp01(1 - (v - kFly - kStay * 0.5f) / (kStay * 0.5f)); }

// Squall: a waterspout runs along the ground and stands up under the other.
void waterspout(Pen &pen, float v, float a, float b, int way, uint64_t now) {
  const float start = a + float(way * 16), x = start + (b - start) * fx::clamp01(v / kFly), shown = fading(v);
  const int tall = 8 + int(44 * fx::ease((v - kFly * 0.7f) / 0.2f)), k = fx::part256(0.86f * shown);
  const float edge = angle(now, 300), sway = angle(now, 260), spin = angle(now, 900);
  for (int y = 0; y < tall; y++) {
    const float w = 3 + float(y) * 0.2f + 1.2f * fx::wave(float(y * 20) + edge), cx = x + 2.4f * fx::wave(float(y * 9) - sway);
    const float slope = fx::divide(50.0f, w);
    const int half = round(w);
    for (int i = -half; i <= half; i++) {
      const float s = fx::wave(float(i) * slope + float(y * 16) - spin);
      pen.mix(round(cx + float(i)), kGround - y, s > 0.55f ? kWhite : s > -0.1f ? Rgb(120, 220, 255) : Rgb(36, 120, 214), k);
    }
  }
  for (int i = 0; i < 14; i++) {
    const float q = float((now * 2 + uint32_t(i * 1000 / 14)) % 1000) / 1000.0f;
    spark(pen, x + float(i & 1 ? 1 : -1) * (4 + q * 15), float(kGround) - 18 * q + 20 * q * q, {200, 245, 255}, (1 - q) * shown);
  }
}

// Kiln: the ground cracks, molten glass rises in blades.
void blades(Pen &pen, float v, float a, float b, int way) {
  constexpr int kBlades = 9;
  const float from = a + float(way * 18), to = b + float(way * 5), shown = fading(v);
  for (int i = 0; i < kBlades; i++) {
    const float part = float(i) / float(kBlades - 1), x = from + (to - from) * part, q = v - kFly * part;
    if (q < 0)
      continue;
    const float h = (7 + float(i) * 2.5f + float(fx::hash_xy(uint32_t(i), 3) % 5)) * fx::ease(q / 0.09f) * shown;
    if (h < 1)
      continue;
    pen.glow(x, float(kGround) - h * 0.4f, 9, {180, 60, 10}, 0.5f * shown);
    const float step = fx::divide(1.0f, h);
    for (int y = 0; y < h; y++) {
      const float up = float(y) * step, w = 3.4f * (1 - up);
      const int half = fx::pen::ceil(w);
      const Rgb middle = fx::pen::mixed({255, 190, 60}, {120, 230, 220}, up), dark = fx::pen::mixed({220, 80, 20}, {30, 120, 150}, up);
      for (int j = -half; j <= half; j++)
        pen.put(round(x + float(j) + float(way * y) * 0.28f), kGround + 1 - y, float(j) < -w * 0.3f ? Rgb(255, 250, 210) : float(j) < w * 0.4f ? middle : dark);
    }
  }
}

// Squall opens an umbrella.
void umbrella(Pen &pen, int x, int y, int half, int way, float open, float hit) {
  const float r = 8 * open - 2 * hit, tall = float(half + 1), flat = fx::divide(1.0f, tall);
  for (int j = -half - 1; j <= half + 1; j++) {
    const float across = float(j) * flat, wide = r * fx::sqrt(fx::clamp01(1 - across * across));
    const int n = round(wide);
    for (int i = 0; i <= n; i++) {
      const float u = fx::divide(float(i), r + 1), rib = across * fx::divide(2.5f, fx::sqrt(1 - u * u * 0.7f)) + 2.5f;
      const bool rim = j < -half || j > half || i == n;
      pen.put(x + way * i, y + j, rim ? kInk : fx::pen::scaled(fx::pen::floor(rib) & 1 ? Rgb(230, 226, 217) : Rgb(24, 150, 160), 1.1f - float(j + half) * flat * 0.2f));
    }
  }
  pen.rect(way > 0 ? x - 8 : x + 1, y, 8, 1, {150, 84, 36});
  pen.put(x + way * (round(r) + 1), y, {255, 208, 58});
}

// Kiln crosses the copper gauntlets, white hot where the blow lands.
void gauntlets(Pen &pen, int x, int y, int half, int way, float hit) {
  const int reach = half * 5 / 4;  // in half pixels
  for (int side = -1; side <= 1; side += 2)
    for (int i = -reach; i <= reach; i++) {
      const int cx = x - way * 2 + round(float(i * side) * 0.275f), cy = y - 3 + (i >> 1);
      for (int j = -3; j <= 3; j++) {
        const bool rim = j == -3 || j == 3;
        const Rgb c = rim ? kInk : j < 0 ? Rgb(255, 190, 110) : j < 2 ? Rgb(226, 110, 44) : Rgb(150, 54, 32);
        pen.put(cx + j, cy, rim ? c : fx::pen::mixed(c, {255, 250, 200}, hit * 0.7f));
      }
    }
  pen.glow(float(x), float(y - 3), 9 + 6 * hit, {200, 80, 10}, 0.35f + 0.6f * hit);
}

// Brine throws bubbles, Thistle a seed head, Volta a ball of sparks, Moth a crescent of dust.
void bubbles(Pen &pen, float x, float y, int way, uint64_t now) {
  constexpr struct { int8_t dx, dy; float r; } kBubbles[4] = {{0, 0, 7}, {-11, 3, 3.4f}, {-17, -3, 2.3f}, {-22, 2, 1.5f}};
  const float bob = angle(now, 200), breath = angle(now, 330);
  for (const auto &b : kBubbles) {
    const float cx = x + float(way * b.dx), cy = y + b.dy + fx::wave(bob + float(b.dx * 9)), r = b.r + 0.4f * fx::wave(breath + b.dx);
    const float inside = (r - 1.3f) * std::fabs(r - 1.3f);
    Pen::rows_of_disc(cx, cy, r, [&](int py, int left, int right) {
      for (int px = left; px <= right; px++) {
        const float dx = float(px) - cx, dy = float(py) - cy;
        const bool rim = dx * dx + dy * dy > inside;
        pen.mix(px, py, rim ? Rgb(200, 250, 255) : Rgb(40, 140, 170), rim ? 243 : 102);
      }
    });
    const int shine = b.r > 4 ? 2 : 1;
    pen.rect(round(cx - r * 0.5f), round(cy - r * 0.55f), shine, shine, kWhite);
  }
}
void seeds(Pen &pen, Canvas &canvas, float x, float y, int way, uint64_t now) {
  const float back = angle(now, 300), turn = angle(now, 620);
  for (int i = 1; i < 8; i++)
    pen.disc(x - float(way) * (4 + float(i) * 2.6f), y + 3.4f * fx::wave(float(i * 60) - back), 1.5f - float(i) * 0.12f, i % 3 ? Rgb(104, 174, 74) : Rgb(246, 134, 160));
  for (int i = 0; i < 10; i++) {
    const float a = float(i) * 25.6f + turn;
    canvas.line(round(x), round(y), round(x + 7 * fx::cowave(a)), round(y + 7 * fx::wave(a)), i & 1 ? Rgb(104, 174, 74) : Rgb(184, 222, 120));
  }
  pen.disc(x, y, 4, {160, 40, 96});
  pen.disc(x - 1, y - 1, 2.2f, {246, 134, 160});
}
void sparks(Pen &pen, Canvas &canvas, float x, float y, uint64_t now) {
  pen.glow(x, y, 15, {30, 110, 200}, 0.9f);
  const int n = int(now / 50 % 100000);
  for (int i = 0; i < 7; i++) {
    float a = float(i) * 36.5f + float(fx::hash_xy(uint32_t(i), uint32_t(n)) % 30), px = x, py = y;
    for (int k = 0; k < 3; k++) {
      const float qx = px + 3.6f * fx::cowave(a), qy = py + 3.6f * fx::wave(a);
      canvas.line(round(px), round(py), round(qx), round(qy), k < 2 ? Rgb(220, 250, 255) : Rgb(90, 190, 255));
      px = qx, py = qy, a += float(fx::hash_xy(uint32_t(i * 7 + k), uint32_t(n)) % 70) - 35;
    }
  }
  pen.disc(x, y, 3, kWhite);
}
void crescent(Pen &pen, float x, float y, int way, uint64_t now) {
  pen.glow(x, y, 13, {120, 40, 150}, 0.8f);
  for (int i = -14; i <= 14; i++) {
    const float u = float(i) / 14, wide = 3.4f * (1 - u * u);
    for (int k = 0; k <= wide; k++)
      pen.put(round(x + float(way) * (5 - 7 * u * u - float(k))), round(y + float(i) * 0.62f), k < 1 ? kWhite : k < 2 ? Rgb(255, 210, 250) : Rgb(200, 110, 226));
  }
  const float drift = angle(now, 150);
  for (int i = 0; i < 14; i++)
    spark(pen, x - float(way) * (3 + float(i) * 1.9f), y + (3 + float(i) * 0.2f) * fx::wave(float(i * 83) + drift), i & 1 ? Rgb(255, 214, 150) : Rgb(226, 150, 250), 1 - float(i) / 15);
}

// Brine: an anchor thrown at the end of its chain, then hauled back.
void anchor(Pen &pen, float v, float a, float b, int way) {
  if (v > kFly + 0.48f)
    return;
  const float k = v < kFly ? fx::ease(v / kFly) : 1 - fx::ease((v - kFly - 0.08f) / 0.4f);
  const float from = a + float(way * 20), x = from + (b - float(way * 7) - from) * k, y = float(kGround - 26) - 9 * fx::wave(k * 128);
  const int links = round(std::fabs(x - from) / 3);
  for (int i = 0; i < links; i++) {
    const float u = fx::divide(float(i), float(links));
    pen.rect(round(from + (x - from) * u), round(float(kGround - 27) + (y - float(kGround - 27)) * u + 2.5f * fx::wave(u * 128)), 2, i & 1 ? 1 : 2,
             i & 1 ? Rgb(90, 96, 120) : Rgb(190, 200, 216));
  }
  const int cx = round(x), cy = round(y);
  const auto put = [&](int u, int w, int h, int r, Rgb c) { pen.rect(way > 0 ? cx + u : cx - u - h + 1, cy + w, h, r, c); };
  for (int o = 1; o >= 0; o--) {
    const Rgb c = o ? kInk : Rgb(150, 162, 184);
    put(-5 - o, -1 - o, 13 + 2 * o, 3 + 2 * o, c);
    put(-3 - o, -4 - o, 2 + 2 * o, 9 + 2 * o, c);
    put(6 - o, -6 - o, 3 + 2 * o, 13 + 2 * o, c);
    put(3 - o, -8 - o, 4 + 2 * o, 3 + 2 * o, c);
    put(3 - o, 6 - o, 4 + 2 * o, 3 + 2 * o, c);
  }
  put(-5, -1, 13, 1, {226, 234, 244});
  put(6, -6, 1, 13, {226, 234, 244});
}

// Thistle: brambles come out of the ground, close around the other and flower.
void brambles(Pen &pen, float v, float a, float b, int way) {
  const float top = 42 * fx::ease(v / kFly) * fading(v), q = fx::clamp01(v / kFly);
  for (int n = 0; n < 5; n++) {
    const float foot = b + float((n - 2) * 9);
    for (int y = 0; y < top; y++) {
      const float u = float(y) / 42;
      const int x = round(foot + (b - foot) * u * 0.7f + (5 + 3 * u) * fx::wave(float(y * 7 + n * 52)));
      pen.rect(x, kGround + 1 - y, 2, 1, n & 1 ? Rgb(46, 124, 62) : Rgb(78, 158, 70));
      if (y % 6 == n)
        pen.rect(x + (y % 12 > 5 ? 2 : -2), kGround - y, 2, 1, {184, 222, 120});
      if (y % 13 == n * 2 && v > kFly) {
        pen.disc(float(x), float(kGround - y), 2, {214, 76, 124});
        pen.put(x, kGround - y, {255, 226, 130});
      }
    }
  }
  const float start = a + float(way * 18);
  for (int i = 0; i < 8 * (1 - q); i++)
    pen.rect(round(start + (b - start) * q - float(way * i * 3)), kGround - (i & 1), 3, 2, {104, 156, 74});
}

// Volta: the last tram of the night, made of light, runs through.
void tram(Pen &pen, Canvas &canvas, float v, float a, float b, int way, uint64_t now) {
  constexpr int kLong = 46, kTall = 27;
  const float x = a - float(way * 70) + (b - a + float(way * 70)) * v / kFly;
  const int wire = fx::part256(0.5f * fading(v));
  for (int i = 0; i < Pen::kWidth; i++)
    if ((x - float(i)) * float(way) > -4)
      pen.mix(i, 11, {150, 240, 255}, wire);
  if (x < -120 || x > Pen::kWidth + 120)
    return;
  for (int u = 0; u < kLong; u++) {
    const int px = round(x + float(way * (8 - u)));
    if (px < 0 || px >= Pen::kWidth)
      continue;
    for (int y = (u < 2 || u > kLong - 3) ? 2 : 0; y < kTall; y++) {
      const bool edge = u == 0 || u == kLong - 1 || y == 0 || y == kTall - 1, pane = y > 5 && y < 14 && u % 9 > 1 && u > 3;
      const Rgb c = edge ? Rgb(220, 250, 255) : pane ? Rgb(255, 236, 160) : y > 16 && y < 20 ? Rgb(255, 150, 60) : Rgb(40, 110, 190);
      pen.mix(px, kGround - 28 + y, c, edge || pane ? 243 : 159);
    }
  }
  const int n = int(now / 42 % 100000);
  canvas.line(round(x - float(way * 14)), kGround - 29, round(x - float(way * 20)), 12, {190, 246, 255});
  pen.glow(x + float(way * 9), float(kGround - 12), 15, {255, 210, 110}, 0.9f);
  pen.disc(x - float(way * 3), float(kGround), 2.4f, {220, 250, 255});
  pen.disc(x - float(way * 31), float(kGround), 2.4f, {220, 250, 255});
  for (int i = 0; i < 12; i++)
    spark(pen, x - float(way * int(fx::hash_xy(uint32_t(i), uint32_t(n)) % 52)), float(kGround - int(fx::hash_xy(uint32_t(i), uint32_t(n + 5)) % 5)), {255, 240, 170}, 1);
  pen.disc(x - float(way * 20), 11, 1.5f + float(n & 1), kWhite);
}

// Moth: a swarm leaves the cape and folds over the other.
void swarm(Pen &pen, float v, float a, float b, int way, uint64_t now) {
  const float shown = fading(v), spread = 1 + 2.4f * fx::clamp01((v - kFly - 0.1f) * 2), from = a + float(way * 6);
  const int k = fx::part256(shown), flap = int(now / 62 % 100000);
  for (int i = 0; i < 38; i++) {
    const float lag = float(i % 10) * 0.022f;
    if (v < lag)
      continue;
    const float q = fx::ease((v - lag) / (kFly - 0.05f)), turn = float(i * 41) + angle(now, 300 + i * 5), r = float(5 + i % 12) * (q < 1 ? 1.0f : spread);
    const int x = round(from + (b - from) * q + r * fx::cowave(turn));
    const int y = round(float(kGround - 27) - 15 * fx::wave(q * 128) * (i % 3 == 0 ? 1.0f : 0.4f) + r * 1.1f * fx::wave(turn)), open = (flap + i) & 1;
    const Rgb c = i % 4 == 0 ? Rgb(255, 214, 150) : i & 1 ? Rgb(246, 134, 160) : Rgb(200, 130, 250);
    pen.mix(x, y, kWhite, k);
    for (int s = -1; s <= 1; s += 2) {
      pen.mix(x + s, y - open, c, k);
      pen.mix(x + s * 2, y - (open ? 2 : -1), c, k * 230 >> 8);
      if (i % 3 == 0)
        pen.mix(x + s * 2, y - open, c, k * 205 >> 8);
    }
  }
  if (v >= kFly)
    pen.glow(b, float(kGround - 26), 20, {110, 40, 150}, 0.5f * shown);
}

// Brine puts the brass first, which rings like a bell.
void helmet(Pen &pen, int x, int y, int way, float hit) {
  for (int n = 0; n < 3 && hit > 0; n++) {
    const float r = 7 + (1 - hit) * 14 + float(n * 4);
    for (int a = -40; a <= 40; a += 3)
      spark(pen, float(x - way * 3) + float(way) * r * fx::icos(a), float(y - 2) + r * fx::isin(a), {255, 214, 130}, hit * (1 - float(n) * 0.28f));
  }
  pen.rect(x - way, y - 7, 2, 1, kWhite);
}

// Thistle: a hedge comes up.
void hedge(Pen &pen, int x, int y, int half, int way, float open, float hit, uint64_t now) {
  constexpr int8_t kLeaf[8] = {1, 2, 3, 3, 3, 2, 1, 1};
  const float top = float(y - half - 1) + (1 - open) * 2 * float(half), wind = angle(now, 90);
  for (int n = 0; float(kGround + 1 - n * 4) > top; n++) {
    const int row = kGround + 1 - n * 4, side = n & 1 ? 1 : -1, sway = way * round(fx::wave(wind + float(n * 40)) - hit * 2);
    for (int i = 0; i < 8; i++)
      for (int j = -kLeaf[i]; j <= kLeaf[i]; j++)
        pen.put(x + sway + side * (i - 2), row - 3 + j - (i >> 1),
                j == kLeaf[i] || j == -kLeaf[i] ? Rgb(12, 42, 40) : j == 0 ? Rgb(184, 222, 120) : j < 0 ? Rgb(104, 174, 74) : Rgb(46, 124, 62));
    if (n % 3 == 1) {
      pen.disc(float(x + sway), float(row - 4), 1.5f, {246, 134, 160});
      pen.put(x + sway, row - 4, {255, 240, 160});
    }
  }
  for (int i = 0; i < 7 && hit > 0; i++)
    spark(pen, float(x) - float(way) * (1 - hit) * float(4 + i * 2), float(y + (i - 3) * 4) + (1 - hit) * 8, {104, 174, 74}, hit);
}

// Volta: a curtain of sparks between the gloves.
void curtain(Pen &pen, Canvas &canvas, int x, int y, int half, int way, float open, float hit, uint64_t now) {
  const uint32_t n = uint32_t(now / 42 % 100000);
  pen.glow(float(x), float(y), float(half + 3), {30, 110, 200}, 0.45f + 0.5f * hit);
  const float end = float(half) * (2 * open - 1);
  for (int c = 0; c < (hit > 0 ? 5 : 3); c++) {
    const int column = x + way * (c * 2 - 2);
    int px = column;
    for (int j = -half; j < end; j += 3) {
      const int next = column + int(fx::hash_xy(uint32_t(c * 9 + j), n) % 5) - 2;
      canvas.line(px, y + j, next, y + j + 3, c & 1 ? kWhite : Rgb(120, 220, 255));
      px = next;
    }
  }
  pen.disc(float(x), float(y - half), 1.6f, kWhite);
  pen.disc(float(x), float(y + half), 1.6f, kWhite);
}

// Moth folds the wings in front: an eye on each.
void wings(Pen &pen, int x, int y, int half, int way, float open, float hit) {
  for (int n = 0; n < 2; n++) {
    const float middle = float(half) * (n ? -0.35f : 0.55f), tall = float(half) * (n ? 0.72f : 0.55f), wide = (n ? 8.0f : 6.0f) * open;
    if (wide < 0.5f)
      continue;
    const float flat = fx::divide(1.0f, tall), thin = fx::divide(1.0f, wide);
    for (int j = -fx::pen::ceil(tall); j <= tall; j++) {
      const float v = float(j) * flat, edge = wide * fx::sqrt(fx::clamp01(1 - v * v));
      const int last = round(edge), row = round(float(y) + middle + float(j));
      const Rgb cloth = fx::pen::mixed({214, 76, 124}, {255, 200, 206}, fx::clamp01(0.5f - v * 0.5f + hit * 0.5f));
      for (int i = -round(edge * 0.6f); i <= last; i++) {
        const float u = float(i) * thin - 0.15f, q = u * u + v * v;  // the square of the distance to the eye
        pen.put(x + way * i, row, q > 0.7056f || i == last ? Rgb(68, 26, 96) : q < 0.0289f ? Rgb(36, 14, 58) : q < 0.1296f ? Rgb(255, 250, 232) : cloth);
      }
    }
  }
  for (int i = 0; i < 12 && hit > 0; i++)
    spark(pen, float(x) + float(way) * (4 + (1 - hit) * float(3 + i % 5 * 2)), float(y) + fx::isin(i * 37) * float(half), {255, 214, 250}, hit);
}

constexpr Rgb kHues[kFighters] = {{90, 200, 255}, {255, 140, 50}, {150, 220, 226}, {170, 230, 90}, {255, 190, 80}, {220, 130, 250}};

}  // namespace

void draw_thrown(Pen &pen, Canvas &canvas, int who, float x, float y, int way, uint64_t now) {
  switch (who) {
    case 0: return whirl(pen, x, y, way, now);
    case 1: return embers(pen, x, y, way, now);
    case 2: return bubbles(pen, x, y, way, now);
    case 3: return seeds(pen, canvas, x, y, way, now);
    case 4: return sparks(pen, canvas, x, y, now);
    default: return crescent(pen, x, y, way, now);
  }
}

void draw_special(Pen &pen, Canvas &canvas, int who, float v, float a, float b, int way, uint64_t now) {
  if (v < 0) {  // light gathers in the hands
    const Rgb hue = kHues[who];
    const float k = 1 + v / kCast;
    pen.glow(a, float(kGround - 24), 10 + 16 * k, hue, 0.5f * k);
    for (int i = 0; i < 18; i++) {
      const float q = fx::wrapf(k * 2 + float(i) / 18, 1.0f), r = 27 * (1 - q);
      spark(pen, a + r * fx::icos(i * 57), float(kGround - 24) + r * fx::isin(i * 57), i & 1 ? kWhite : hue, q);
    }
    return;
  }
  switch (who) {
    case 0: return waterspout(pen, v, a, b, way, now);
    case 1: return blades(pen, v, a, b, way);
    case 2: return anchor(pen, v, a, b, way);
    case 3: return brambles(pen, v, a, b, way);
    case 4: return tram(pen, canvas, v, a, b, way, now);
    default: return swarm(pen, v, a, b, way, now);
  }
}

void draw_guard(Pen &pen, Canvas &canvas, int who, int x, bool low, int way, float open, float hit, uint64_t now) {
  const int y = kGround - (who == 2 ? (low ? 19 : 28) : low ? 12 : 21), half = low ? 11 : 15, at = x + way * (who == 2 ? 11 : 10);
  switch (who) {
    case 0: return umbrella(pen, at, y, half, way, open, hit);
    case 1: return gauntlets(pen, at, y, half, way, hit);
    case 2: return helmet(pen, at, y, way, hit);
    case 3: return hedge(pen, at, y, half, way, open, hit, now);
    case 4: return curtain(pen, canvas, at, y, half, way, open, hit, now);
    default: return wings(pen, at, y, half, way, open, hit);
  }
}

void draw_burst(Pen &pen, float x, float y, float u, float r, Rgb c, int points) {
  const int cx = round(x), cy = round(y);
  if (u < 0.5f) {  // a star that opens
    const float size = r * (0.55f + u);
    const int reach = fx::pen::ceil(size);
    const Rgb pale = fx::pen::mixed(c, kWhite, 0.55f);
    for (int j = -reach; j <= reach; j++)
      for (int i = -reach; i <= reach; i++) {
        const int square = i * i + j * j;
        if (float(square) > size * size)
          continue;
        const float beam = std::fabs(fx::wave(fx::turn_of(float(i), float(j)) * float(points) * 0.5f + 30));
        const float edge = size * (0.42f + 0.58f * beam * beam * beam), far = float(square), limit = edge * edge;
        if (far <= limit)
          pen.put(cx + i, cy + j, far < limit * 0.25f ? kWhite : far < limit * 0.6f ? pale : c);
      }
  }
  for (int i = 0; i < 10; i++) {  // then its splinters
    const float a = float(i) * 25.6f + 9, far = r * (0.5f + u * (1.2f + float(i % 3) * 0.4f)), fall = u * u * 6;
    const float dx = fx::cowave(a), dy = fx::wave(a);
    spark(pen, x + dx * far, y + dy * far + fall, i & 1 ? c : kWhite, 1 - u);
    spark(pen, x + dx * (far - 1.5f), y + dy * (far - 1.5f) + fall, c, 0.7f * (1 - u));
  }
}

}  // namespace fighters
}  // namespace megazillo
