#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "cork.h"

#include <algorithm>
#include <cmath>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"
#include "../zilloscope_fx/palette.h"

namespace zillominee {

using namespace zilloscope;
using fx::clamp01;
using fx::Colorf;
using fx::cowave;
using fx::decay;
using fx::ease;
using fx::Frame;
using fx::hash32;
using fx::kParty;
using fx::rangef;
using fx::sin_phase;
using fx::unit_xy;
using fx::wave;

namespace {

constexpr int W = 35, H = 25;
constexpr uint32_t kPeriodMs = 12000, kPopMs = 5200;  // a bottle; when it pops
constexpr float kNeck = 14.5f, kLip = 20.4f;          // heights along the bottle, from its base
constexpr Colorf kFoam{255, 238, 190};

// The bottle, in its own coordinates: a point is at v along its axis and at u across, from the middle of its base.
struct Bottle {
  float x, y, along_x, along_y;
  float px(float v, float u) const { return x + v * along_x + u * along_y; }
  float py(float v, float u) const { return y - v * along_y + u * along_x; }
};

float half_width(float v) {
  return v < 0 ? 0 : v < 11 ? 4 : v < 15.5f ? 4 - 2.4f * ease((v - 11) * (1 / 4.5f)) : v < 19 ? 1.6f : v < kLip ? 2.1f : 0;
}

void draw_bottle(Frame &f, const Bottle &b, bool corked, float pressure) {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      const float dx = float(x) - b.x, dy = float(y) - b.y;
      const float v = dx * b.along_x - dy * b.along_y, u = dx * b.along_y + dy * b.along_x;
      if (v < -0.5f || v > 23 || u < -4.5f || u > 4.5f)
        continue;
      const bool cork = corked && v >= kLip;
      const float half = cork ? 1.5f : half_width(v), a = clamp01(half - std::fabs(u) + 0.5f) * clamp01(v + 0.5f);
      if (half == 0 || a <= 0)
        continue;
      const float round = clamp01((u + 4) * 0.125f);  // from its lit side to its dark one
      Colorf c;
      if (cork)
        c = {205, 150, 95};
      else if (v >= kNeck)  // the foil
        c = mix(Colorf{255, 215, 100}, Colorf{165, 105, 20}, clamp01((u + 2) * 0.25f));
      else if (v > 3.5f && v < 9)  // the label
        c = std::fabs(v - 6.2f) < 0.7f && std::fabs(u) < 2.4f ? Colorf{200, 60, 50}
                                                              : mix(Colorf{255, 240, 205}, Colorf{190, 165, 120}, round);
      else if (u < -2 && u > -3.2f && v < 12)  // the light on the glass
        c = {190, 255, 205};
      else
        c = mix(Colorf{60, 175, 85}, Colorf{8, 58, 30}, round);
      f.mix(float(x), float(y), pressure > 0 ? mix(c, Colorf{255, 120, 60}, pressure) : c, a);
    }
}

// The jet, t seconds after the pop: 190 drops, each 1.6 s in the air.
void jet(Frame &f, uint32_t seed, uint32_t bottle, float x, float y, float turn, float t) {
  for (uint32_t i = 0; i < 190; i++) {
    const float born = float(i) * 0.0145f, age = t - born;
    if (age < 0 || age > 1.6f)
      continue;
    Rng r = fx::rng_of(seed, bottle, i, 7);
    const float a = turn + rangef(r, -20, 20);
    const float way = rangef(r, 18, 44) * (1 - 0.26f * born) * (1 - decay(1.6f * age)) / 1.6f;
    const float px = x + wave(a) * way, py = y - cowave(a) * way + 9 * age * age, k = 1.5f - age * (1.5f / 1.6f);
    const Colorf c = i % 4 ? kFoam : Colorf{255, 190, 60};
    f.splat(px, py, c, k);
    if (i % 3 == 0) {  // a larger one
      f.splat(px + 0.8f, py + 0.5f, c, k * 0.8f);
      f.splat(px, py + 1, c, k * 0.6f);
    }
  }
}

// The foam that runs down the neck, then the tide that rises from the bottom and goes down.
void foam(Frame &f, const Bottle &b, uint32_t at, float t) {
  const float run = ease(t / 1.4f) * (1 - ease((t - 3) / 1.5f)), tide = 4.2f * ease((t - 0.5f) / 2.2f) * (1 - ease((t - 3.6f) / 2.2f));
  if (run > 0.05f)
    for (int i = 0; i < 16; i++) {
      const float v = 20.5f - fx::wrapf(float(i) * 0.7f + t * 3.2f, 11) * run, u = half_width(v) - 0.2f + unit_xy(i, 3);
      f.mix(b.px(v, u), b.py(v, u), Colorf{255, 246, 220}, 0.9f * run);
    }
  if (tide < 0.05f)
    return;
  for (int x = 0; x < W; x++) {
    const float top = H - tide - 0.175f * tide * sin_phase(at + uint32_t(x) * 170, 1700);
    for (int y = std::max(0, int(top)); y < H; y++)
      f.mix(float(x), float(y), mix(Colorf{255, 225, 160}, Colorf{255, 252, 238}, unit_xy(x + int(at / 300), y)),
            clamp01(float(y) - top + 1));
  }
}

}  // namespace

void CorkEffect::start(Canvas &, Rng &rng) { seed_ = rng.next(); }

void CorkEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  const auto c = fx::cycle_at(now, kPeriodMs, 0);
  const float t = (float(c.at) - kPopMs) / 1000;  // seconds since the pop
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  f.fill(Colorf{12, 5, 30}, Colorf{34, 8, 40});
  for (uint32_t i = 0; i < 7; i++)  // the lights of the room, out of focus
    f.glow(float(hash32(seed_, i, 1) % W), float(hash32(seed_, i, 2) % 18), float(3 + i % 3), kParty[i % 6],
           0.13f + 0.07f * sin_phase(now + i * 700, 3300));

  const float pressure = clamp01((float(c.at) - 900) / (kPopMs - 900));
  const float away = 16 * (1 - ease(float(c.at) / 600) + ease((float(c.at) - 11300) / 700));  // it slides in, then out
  const float shake = t < 0 ? 6 * pressure * pressure * sin_phase(c.at, 140) : 3 * decay(t * 4) * sin_phase(c.at, 160);
  const float turn = 27 + shake;  // about 38 degrees to the right
  const Bottle bottle{5 - away, 25 + away * 0.4f, wave(turn), cowave(turn)};
  const float tip_x = bottle.px(21, 0), tip_y = bottle.py(21, 0);
  if (t > 0 && t < 4.5f) {
    jet(f, seed_, c.index, tip_x, tip_y, turn, t);
    f.glow(tip_x, tip_y, 8, Colorf{255, 245, 210}, 1.2f * decay(t * 8));
  }
  draw_bottle(f, bottle, t < 0, t < 0 ? 0.35f * pressure * pressure * (0.5f + 0.5f * sin_phase(c.at, 280)) : 0);
  if (t > 0.1f && t < 6)
    foam(f, bottle, c.at, t);
  if (t > 0 && t < 3) {  // the cork
    const float way = 46 * (1 - decay(1.3f * t));
    const float x = fx::bounce(tip_x + bottle.along_x * way, W - 2);
    const float y = std::fabs(tip_y - bottle.along_y * way * 0.8f + 5 * t * t);
    f.set(x, y, Colorf{235, 180, 120});
    f.set(x + 1, y, Colorf{205, 150, 95});
    f.set(x, y + 1, Colorf{205, 150, 95});
    f.set(x + 1, y + 1, Colorf{150, 100, 60});
  }
  if (t > 0.05f && t < 1.5f)
    for (int i = 0; i < 4; i++) {
      const char letter[2] = {"POP!"[i], 0};
      const int y = 2 + i % 2 - fx::round_js(2 * sin_phase(c.at + uint32_t(i) * 120, 480) * decay(t * 2));
      f.text(2 + i * 6, y + 1, letter, 1, 1, Colorf{30, 5, 25});
      f.text(1 + i * 6, y, letter, 1, 1, kParty[i * 2 % 6]);
    }
  f.out(canvas);
}

void register_cork(Registry &registry) { registry.effects().add<CorkEffect>("cork"); }

}  // namespace zillominee
