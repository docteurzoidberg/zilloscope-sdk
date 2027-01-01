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
float angle(uint64_t now, float per_second) { return fx::table_phase(now, int(per_second * 1000)); }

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

}  // namespace

void draw_thrown(Pen &pen, int who, float x, float y, int way, uint64_t now) {
  if (who == 0)
    whirl(pen, x, y, way, now);
  else
    embers(pen, x, y, way, now);
}

void draw_special(Pen &pen, int who, float v, float a, float b, int way, uint64_t now) {
  if (v < 0) {  // light gathers in the hands
    const Rgb hue = who == 0 ? Rgb(90, 200, 255) : Rgb(255, 140, 50);
    const float k = 1 + v / kCast;
    pen.glow(a, float(kGround - 24), 10 + 16 * k, hue, 0.5f * k);
    for (int i = 0; i < 18; i++) {
      const float q = fx::wrapf(k * 2 + float(i) / 18, 1.0f), r = 27 * (1 - q);
      spark(pen, a + r * fx::icos(i * 57), float(kGround - 24) + r * fx::isin(i * 57), i & 1 ? kWhite : hue, q);
    }
  } else if (who == 0) {
    waterspout(pen, v, a, b, way, now);
  } else {
    blades(pen, v, a, b, way);
  }
}

void draw_guard(Pen &pen, int who, int x, bool low, int way, float open, float hit) {
  const int y = kGround - (low ? 12 : 21), half = low ? 11 : 15;
  if (who == 0)
    umbrella(pen, x + way * 10, y, half, way, open, hit);
  else
    gauntlets(pen, x + way * 10, y, half, way, hit);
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
