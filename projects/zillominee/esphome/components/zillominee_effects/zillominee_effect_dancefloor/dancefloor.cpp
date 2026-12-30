#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "dancefloor.h"

#include <algorithm>
#include <cstdlib>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"
#include "../zilloscope_gfx/drawing.h"

namespace zillominee {

using namespace zilloscope;
using fx::Colorf;
using fx::Frame;
using fx::hash32;
using fx::scaled;
using fx::sin_phase;

namespace {

constexpr int W = 35, H = 25, kFloor = 16;  // the first row of the floor
constexpr uint32_t kBeatMs = 495;           // about 121 beats a minute
constexpr Colorf kParty[6] = {{255, 60, 90}, {255, 170, 30}, {255, 230, 80}, {60, 220, 120}, {50, 170, 255}, {190, 90, 255}};

// ---- the dancers: h hair, s skin, t top, p trousers, k shoes ----

constexpr const char *kUp[] = {"s.....s", "s.hhh.s", "t.sss.t", "t.sss.t", ".ttttt.", "..ttt..",
                               "..ttt..", "..ppp..", "..p.p..", "..p.p..", ".p...p.", ".k...k."};
constexpr const char *kPoint[] = {"......s", "..hhh.s", "..sss.t", "..ssst.", ".tttt..", "t.ttt..",
                                  ".sttt..", "..ppp..", "..p.p..", ".p..p..", ".p..p..", ".k..kk."};
constexpr const char *kLow[] = {".......", ".......", "..hhh..", "..sss..", "..sss..", "sttttts",
                                "..ttt..", "..ttt..", ".ppppp.", ".p...p.", ".p...p.", "kk...kk"};
constexpr Ink kPink[] = {{'h', Rgb(70, 35, 15)}, {'s', Rgb(240, 175, 130)}, {'t', Rgb(255, 60, 120)},
                         {'p', Rgb(90, 60, 220)}, {'k', Rgb(255, 255, 255)}};
constexpr Ink kYellow[] = {{'h', Rgb(255, 200, 60)}, {'s', Rgb(255, 200, 160)}, {'t', Rgb(255, 215, 60)},
                           {'p', Rgb(255, 215, 60)}, {'k', Rgb(255, 90, 60)}};
constexpr Ink kTeal[] = {{'h', Rgb(25, 20, 30)}, {'s', Rgb(140, 85, 55)}, {'t', Rgb(60, 230, 200)},
                         {'p', Rgb(235, 235, 245)}, {'k', Rgb(255, 170, 40)}};
DRAWING_CHECK(kUp, kPink);
DRAWING_CHECK(kPoint, kYellow);
DRAWING_CHECK(kLow, kTeal);

struct Pose {
  Drawing drawing;
  bool mirrored, low;
};
constexpr Pose kPoses[8] = {{drawing(kPoint), false, false}, {drawing(kLow), false, true},
                            {drawing(kPoint), true, false},  {drawing(kLow), false, true},
                            {drawing(kUp), false, false},    {drawing(kLow), false, true},
                            {drawing(kUp), false, false},    {drawing(kLow), false, true}};
constexpr Inks kOutfits[3] = {make_inks(kPink), make_inks(kYellow), make_inks(kTeal)};

// ---- the floor: tiles of 5 x 3, their right and lower edges darker ----

void floor_tiles(Frame &f, uint32_t seed, uint32_t beat, float pulse) {
  const uint32_t pattern = (beat >> 3) % 3;
  for (int j = 0; j < 3; j++)
    for (int i = 0; i < 7; i++) {
      uint32_t n, color;
      bool lit;
      if (pattern == 2) {  // at random
        n = hash32(seed, uint32_t(i), uint32_t(j), beat);
        lit = n % 5 < 3, color = (n >> 4) % 6;
      } else {  // diagonals, or rings that open from the middle
        n = pattern == 0 ? uint32_t(i + j) + beat : uint32_t(std::max(std::abs(i - 3), std::abs(j - 1))) + 60 - beat % 60;
        lit = n % 2 == 0, color = n % 6;
      }
      const float k = lit ? 0.45f + 0.45f * pulse : 0.1f;
      const Colorf tile = mix(Colorf{6, 2, 12}, kParty[color], k), edge = mix(Colorf{6, 2, 12}, kParty[color], k * 0.45f);
      for (int y = 0; y < 3; y++)
        for (int x = 0; x < 5; x++)
          f.put(i * 5 + x, kFloor + j * 3 + y, x == 4 || y == 2 ? edge : tile);
    }
}

}  // namespace

void DancefloorEffect::start(Canvas &, Rng &rng) { seed_ = rng.next(); }

void DancefloorEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  const uint32_t beat = uint32_t(now / kBeatMs), into_ms = uint32_t(now % kBeatMs);
  const float pulse = fx::decay(float(into_ms) * (2.5f / kBeatMs));
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);

  for (int y = 0; y < kFloor; y++) {
    const Colorf c = mix(Colorf{10, 3, 22}, Colorf{30, 6, 40}, float(y) / kFloor);
    for (int x = 0; x < W; x++)
      f.put(x, y, c);
  }
  floor_tiles(f, seed_, beat, pulse);
  for (int b = 0; b < 3; b++) {  // the beams, swinging, end where the floor begins
    const float target = 5.5f + float(b * 12) + 4 * sin_phase(now + uint32_t(b) * 900, 3960);
    f.beam({0, kFloor - 1, 17, target, 0.5f, 3.2f, 0.26f, 0.26f}, kParty[(uint32_t(b) * 2 + (beat >> 2)) % 6]);
  }
  for (int y = -2; y <= 2; y++)  // the mirror ball
    for (int x = -2; x <= 2; x++) {
      if (x * x + y * y > 5)
        continue;
      const uint32_t h = hash32(seed_, uint32_t(x + 2) + uint32_t(now / 165), uint32_t(y + 2));
      f.put(17 + x, 2 + y, h % 5 == 0 ? Colorf{255, 255, 255}
                                      : mix(Colorf{70, 75, 110}, Colorf{170, 180, 215}, float(h >> 4 & 15) / 15));
    }
  const uint32_t apart = (beat >> 3) % 2 ? 0 : 3;
  for (uint32_t i = 0; i < 3; i++) {
    const Pose &pose = kPoses[(beat + i * apart) % 8];
    const int x = 2 + int(i) * 12, hop = into_ms < kBeatMs * 3 / 10 && !pose.low ? 1 : 0;
    for (int dx = 1; dx < 6; dx++)  // the shadow
      f.mix(float(x + dx), 22, Colorf{0, 0, 0}, 0.6f);
    f.draw(pose.drawing, kOutfits[i], float(x), float(10 - hop), pose.mirrored);
  }
  f.out(canvas);
}

void register_dancefloor(Registry &registry) { registry.effects().add<DancefloorEffect>("dancefloor"); }

}  // namespace zillominee
