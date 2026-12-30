#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "party.h"

#include <algorithm>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"
#include "../zilloscope_fx/palette.h"
#include "../zilloscope_gfx/drawing.h"

namespace zillominee {

using namespace zilloscope;
using fx::Colorf;
using fx::cowave;
using fx::decay;
using fx::ease;
using fx::Frame;
using fx::hash32;
using fx::kParty;
using fx::sin_phase;
using fx::wave;

namespace {

constexpr int W = 35, H = 25;
constexpr Colorf kWhite{255, 255, 255};

// ---- the two of them, in the lower corners: w pompon, y hat, z its stripe, h hair, s skin, k eye, r cheek, t top ----

constexpr const char *kFace[] = {"...w...", "..yy...", "..zzy..", ".yyyy..", ".ssss..", "hsksks.",
                                 "hssssss", "hsssr..", ".sss...", "tttt...", "ttttt.."};
constexpr Ink kLeft[] = {{'w', Rgb(255, 255, 255)}, {'y', Rgb(255, 80, 130)}, {'z', Rgb(255, 255, 255)},
                         {'h', Rgb(170, 80, 30)},   {'s', Rgb(255, 200, 155)}, {'k', Rgb(30, 18, 28)},
                         {'r', Rgb(230, 130, 110)}, {'t', Rgb(60, 130, 255)}};
constexpr Ink kRight[] = {{'w', Rgb(255, 255, 255)}, {'y', Rgb(60, 220, 200)}, {'z', Rgb(255, 230, 90)},
                          {'h', Rgb(30, 20, 30)},    {'s', Rgb(165, 105, 70)}, {'k', Rgb(30, 18, 28)},
                          {'r', Rgb(230, 130, 110)}, {'t', Rgb(255, 170, 40)}};
DRAWING_CHECK(kFace, kLeft);
DRAWING_CHECK(kFace, kRight);
constexpr Inks kFaces[2] = {make_inks(kLeft), make_inks(kRight)};
constexpr Colorf kStripe{255, 235, 90}, kPaper[2] = {{150, 80, 255}, {255, 60, 100}};

// How far a blower is unrolled, 0 to 1, for a blow that starts at `from` ms.
float blow(float at, float from) { return ease((at - from) / 160) * (1 - ease((at - from - 520) / 260)); }

void blower(Frame &f, int side, uint32_t at) {
  const float out = std::max(blow(float(at), side ? 1300 : 300), blow(float(at), 2300));
  const auto put = [&](int x, int y, const Colorf &c) { f.set(float(side ? W - 1 - x : x), float(y), c); };
  Inks inks = kFaces[side];
  if (out > 0.1f)
    inks.of[int('r')] = Rgb(255, 110, 100);  // red with effort
  f.draw(drawing(kFace), inks, side ? W - 7 : 0, 14, side == 1);
  constexpr int kMouth = 21;
  put(5, kMouth, Colorf{250, 250, 255});
  const float length = 1 + out * 8.5f;
  for (int i = 0; float(i) < length; i++) {
    const Colorf &c = i / 2 % 2 ? kStripe : kPaper[side];
    put(6 + i, kMouth, c);
    put(6 + i, kMouth - 1, mix(c, kWhite, 0.3f));
  }
  const float r = 1.9f - 1.5f * out;  // the coil at its end
  const int cx = fx::round_js(6 + length + r * 0.6f), cy = fx::round_js(kMouth - r);
  for (int y = -2; y <= 2; y++)
    for (int x = -2; x <= 2; x++)
      if (float(x * x + y * y) <= r * r + 0.3f)
        put(cx + x, cy + y, (x + y) % 2 ? kStripe : kPaper[side]);
}

// ---- the streamers ----

void streamers(Frame &f, uint64_t now) {
  static constexpr int kX[4] = {3, 12, 22, 31};
  for (int s = 0; s < 4; s++) {
    const uint32_t sway = uint32_t(5000 + 900 * sin_phase(now + uint32_t(s) * 700, 4200));
    for (int k = 0; k < 16 + s % 2 * 8; k++) {
      const uint32_t curl = uint32_t(k * 110 + s * 500);
      const Colorf c = scaled(kParty[(s + 1) % 6], 0.55f + 0.45f * sin_phase(curl + 250, 1000));
      f.splat(float(kX[s]) + 1.7f * sin_phase(curl + sway, 1000), float(k) * 0.5f, c, 0.75f);
    }
  }
}

// ---- the balloons: b the balloon, w its light ----

constexpr const char *kBalloon[] = {".bbb.", "bwbbb", "bwbbb", "bbbbb", ".bbb.", "..b.."};
constexpr float kClimb = 0.0075f;  // pixels a millisecond

void balloon(Frame &f, uint32_t seed, uint64_t now, uint32_t i) {
  const auto k = fx::cycle_at(now, 5200 + i * 430, i * 1130);
  Rng r = fx::rng_of(seed, i, k.index);
  const int left = 3 + int(r.below(W - 10));
  const int burst = r.range(3, 11);  // the row where it bursts
  const Colorf &color = kParty[(i + k.index) % 6];
  const int x = left + fx::round_js(1.2f * sin_phase(k.at + i * 400, 2600));
  const float t = (float(k.at) - float(H + 1 - burst) / kClimb) / 1000;  // seconds since it burst
  if (t < 0) {
    const int y = fx::round_js(H + 1 - float(k.at) * kClimb);
    for (int j = 0; j < 5; j++)  // its string
      f.mix(float(x + 2 + fx::round_js(0.7f * sin_phase(k.at + uint32_t(j) * 260, 1300))), float(y + 6 + j),
            Colorf{220, 210, 235}, 0.45f);
    for (int b = 0; b < 6; b++)
      for (int a = 0; a < 5; a++)
        if (kBalloon[b][a] != '.')
          f.mix(float(x + a), float(y + b), kBalloon[b][a] == 'w' ? mix(color, kWhite, 0.75f) : color, 0.94f);
  } else if (t < 1.1f) {
    const float cx = float(x + 2), cy = float(burst + 2), slowed = 1 - decay(5 * t);
    f.glow(cx, cy, 5, kWhite, decay(t * 14));
    for (uint32_t s = 0; s < 14; s++) {
      const float a = float(s * 256 / 14), way = float(4 + hash32(seed, i, s) % 5) * slowed;
      f.splat(cx + wave(a) * way, cy + cowave(a) * way + 5 * t * t, s % 3 ? color : kWhite, 1.2f * (1 - t / 1.1f));
    }
  }
}

}  // namespace

void PartyEffect::start(Canvas &, Rng &rng) { seed_ = rng.next(); }

void PartyEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  f.fill(Colorf{16, 8, 48}, Colorf{60, 14, 62});
  streamers(f, now);
  for (uint32_t i = 0; i < 5; i++)
    balloon(f, seed_, now, i);
  for (int side = 0; side < 2; side++)
    blower(f, side, uint32_t(now % 3960));
  f.out(canvas);
}

void register_party(Registry &registry) { registry.effects().add<PartyEffect>("party"); }

}  // namespace zillominee
