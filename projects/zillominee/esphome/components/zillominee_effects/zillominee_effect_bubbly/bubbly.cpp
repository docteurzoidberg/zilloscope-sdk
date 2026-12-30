#include "../zilloscope_fx/hot.h"  // first: -O2 in a -Os firmware
#include "bubbly.h"

#include <algorithm>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/frame.h"

namespace zillominee {

using namespace zilloscope;
using fx::clamp01;
using fx::Colorf;
using fx::decay;
using fx::ease;
using fx::Frame;
using fx::hash32;
using fx::sin_phase;

namespace {

constexpr int W = 35, H = 25;
constexpr uint32_t kGlassMs = 40000, kPourMs = 4200, kDrainMs = 37500;  // a glass; it is full; it empties

// The wine under its surface, the foam on it, the dark above.
void wine(Frame &f, uint64_t now, float level, float foam, float slosh) {
  for (int x = 0; x < W; x++) {
    const uint64_t column = now + uint32_t(x) * 60, ripple = now + uint32_t(x) * 230;
    const float surface = level + slosh * sin_phase(column, 2100) + 0.4f * sin_phase(ripple, 3100);
    for (int y = 0; y < H; y++) {
      const float d = float(y) - surface;
      Colorf c = mix(Colorf{20, 5, 18}, Colorf{10, 2, 10}, float(y) / H);
      if (d >= 0) {
        const float shaft = 0.1f * sin_phase(now + uint32_t(x * 3 + y) * 190, 7000);
        c = mix(Colorf{245, 172, 52}, Colorf{120, 48, 4}, clamp01(clamp01(d * (1 / 21.0f)) + shaft));
      }
      const float white = clamp01(d + foam + 0.5f) * clamp01(1 - d);
      if (white > 0) {
        const float grain = fx::unit_xy(x + int(now / 700 % 4096), y * 3 + int(now / 460 % 4096));
        c = mix(c, mix(Colorf{225, 190, 130}, Colorf{255, 250, 230}, grain), white);
      }
      f.put(x, y, c);
    }
  }
}

// Strings of bubbles from seven points of the bottom, four in each, then larger ones anywhere.
void bubbles(Frame &f, uint32_t seed, uint64_t now, float level) {
  for (uint32_t i = 0; i < 40; i++) {
    const bool string = i < 28;
    const uint32_t from = i >> 2, period = string ? 2600 : 3000 + i * 60;
    const auto c = fx::cycle_at(now, period, string ? i % 4 * 650 + from * 370 : hash32(seed, i, 7) % period);
    const float u = float(c.at) / float(period);
    const float foot = float(string ? 2 + from * 5 + hash32(seed, from) % 3 : hash32(seed, i, c.index) % W);
    const float x = foot + 0.7f * sin_phase(c.at + i * 300, 1100), y = H + 0.5f - (H + 1) * u * fx::sqrt(u);
    if (y > level + 0.8f)
      f.splat(x, y, Colorf{255, 240, 180}, 0.35f + 0.65f * u);
    if (!string && u > 0.5f && y > level + 1.5f) {
      f.splat(x + 1, y, Colorf{255, 230, 150}, 0.45f);
      f.splat(x, y + 1, Colorf{255, 230, 150}, 0.35f);
    }
  }
}

}  // namespace

void BubblyEffect::start(Canvas &, Rng &rng) { seed_ = rng.next(); }

void BubblyEffect::render(Canvas &canvas, uint64_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = pace_.at(elapsed_ms);
  const float t = float(uint32_t(now % kGlassMs)), settled = std::max(0.0f, t - kPourMs);
  const float level = (H + 2) - (H - 3) * ease(t / kPourMs) + (H + 6) * ease((t - kDrainMs) / (kGlassMs - kDrainMs));
  light_.resize(size_t(W) * H * 3);
  Frame f(light_, W, H);
  wine(f, now, level, 1.6f + 5.5f * ease(t / 2500) * decay(settled / 2600), 0.35f + 1.5f * decay(settled / 3500));
  if (t < 3800)  // the stream that fills it
    for (int y = 0; float(y) < level && y < H; y++)
      for (int k = 0; k < 3; k++)
        f.mix(float(25 + k + fx::round_js(0.6f * sin_phase(now + uint32_t(y) * 80, 900))), float(y),
              Colorf{255, float(200 - k * 25), 80}, 0.9f);
  bubbles(f, seed_, now, level);
  f.out(canvas);
}

void register_bubbly(Registry &registry) { registry.effects().add<BubblyEffect>("bubbly"); }

}  // namespace zillominee
