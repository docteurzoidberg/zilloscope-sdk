#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "fireworks.h"

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"
#include "../zilloscope_fx/shells.h"

namespace zillominee {

using namespace zilloscope;
using fx::Colorf;
using fx::Frame;
using fx::hash32;
using fx::sin_phase;

namespace {

constexpr int W = 35, H = 25;
constexpr fx::ShellSky kSky{20, 6, W - 7, 5, 10, 7, 10};
constexpr uint32_t kShowMs = 24000, kFinaleMs = 17000;  // the show; when its finale starts
constexpr int kLaunchers = 4, kMore = 3;

// The launchers of the finale: a shell that left before its end is seen to the last spark.
float finale(Frame &f, uint32_t seed, uint64_t now) {
  float light = 0;
  for (uint32_t s = 0; s < kMore; s++) {
    const auto c = fx::cycle_at(now, 2750 + s * 260, 400 + s * 910);
    if ((now + kShowMs - c.at) % kShowMs >= kFinaleMs)
      light += fx::shell(f, kSky, hash32(seed, s, 9), c.index, c.at);
  }
  return light;
}

}  // namespace

void FireworksEffect::start(Canvas &, Rng &rng) {
  seed_ = rng.next();
  roofs_.clear();
  Rng r = fx::rng_of(seed_, 1);
  while (roofs_.size() < W) {
    const uint32_t width = 3 + r.below(4);
    const uint32_t height = 3 + r.below(5);
    roofs_.insert(roofs_.end(), width, uint8_t(H - height));
  }
}

void FireworksEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  f.fill(Colorf{2, 3, 16}, Colorf{22, 10, 42});
  for (uint32_t i = 0; i < 14; i++)  // the stars
    f.add(float(hash32(seed_, i, 5) % W), float(hash32(seed_, i, 6) % 16), Colorf{150, 160, 200},
          0.25f + 0.2f * sin_phase(now + i * 700, 2400 + i * 130));
  float light = fx::shells(f, kSky, seed_, now, kLaunchers);
  light = fx::clamp01(light + finale(f, seed_, now));
  const Colorf edge = mix(Colorf{5, 5, 14}, Colorf{120, 90, 110}, light * 0.7f);
  const Colorf wall = mix(Colorf{5, 5, 14}, Colorf{120, 90, 110}, light * 0.18f);
  for (int x = 0; x < W; x++)
    for (int y = roofs_[size_t(x)]; y < H; y++) {
      const bool window = y > roofs_[size_t(x)] && y % 2 == 0 && x % 2 == 1 && fx::unit_xy(x, y) > 0.5f &&
                          sin_phase(now + hash32(seed_, uint32_t(x), uint32_t(y)) % 9000, 9000) > -0.6f;
      f.put(x, y, window ? Colorf{150, 105, 35} : y == roofs_[size_t(x)] ? edge : wall);
    }
  f.out(canvas);
}

void register_fireworks(Registry &registry) { registry.effects().add<FireworksEffect>("fireworks"); }

}  // namespace zillominee
