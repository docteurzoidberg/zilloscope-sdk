#include "hot.h"  // first: -O2 in a -Os firmware
#include "shells.h"

#include <algorithm>

#include "cycles.h"
#include "palette.h"

namespace zilloscope {
namespace fx {

namespace {

enum Kind { PEONY, RING, TWO_RINGS, WILLOW, GLITTER, KINDS };

}  // namespace

float shell(Frame &f, const ShellSky &sky, uint32_t seed, uint32_t number, uint32_t at) {
  if (at >= kShellRiseMs + kShellBurstMs)
    return 0;
  Rng r = rng_of(seed, number, 11);
  const float x = float(r.range(sky.left, sky.right));
  const float top = float(r.range(sky.top, sky.bottom));
  const int kind = int(r.below(KINDS));
  const int hue = int(r.below(6));
  const float reach = float(r.range(sky.near, sky.far));
  const float lean = rangef(r, -3, 3);
  const int second = (hue + r.range(1, 3)) % 6;
  if (at < kShellRiseMs) {
    for (int k = 0; k < 5; k++) {
      const float u = clamp01((float(at) - float(k * 45)) / kShellRiseMs), e = 1 - (1 - u) * (1 - u);
      f.splat(x + lean * (1 - e), sky.ground + (top - sky.ground) * e, Colorf{255, 200, 130},
              k ? 0.35f * (1 - float(k) * 0.2f) : 0.9f);
    }
    return 0;
  }
  const uint32_t age = at - kShellRiseMs;
  const float seconds = float(age) / 1000, life = clamp01(1.25f * (1 - float(age) / kShellBurstMs));
  const bool willow = kind == WILLOW;
  const Colorf young = willow ? Colorf{255, 200, 90} : kParty[hue], old = willow ? Colorf{255, 110, 10} : kParty[second];
  const Colorf color = mix(old, young, life);
  f.glow(x, top, 5, Colorf{255, 255, 255}, 0.9f * decay(float(age) / 90));
  // How far the sparks and their trails have come: the same for all of them.
  const int trail = willow ? 6 : 3;
  float way[7], fall[7], light[7];
  for (int k = 0; k <= trail; k++) {
    const float t = std::max(0.0f, seconds - float(k) * (willow ? 0.095f : 0.055f));
    way[k] = reach * (1 - decay(3.4f * t));
    fall[k] = (willow ? 3.6f : 1.8f) * t * t;
    light[k] = life * (k ? 0.6f * (1 - float(k) * 0.125f) : 1.7f);
  }
  const int count = kind == RING ? 14 : willow ? 12 : 18;
  for (int i = 0; i < count; i++) {
    const uint32_t hash = hash32(seed, number, uint32_t(i));
    const float a = float(i * 256 / count + int(hash & 7));
    const float far = kind == RING ? 1.0f : kind == TWO_RINGS ? (i % 2 ? 1.0f : 0.5f) : 0.75f + 0.25f * unit_of(hash);
    const float dx = wave(a) * far, dy = cowave(a) * far;
    const float glitter = kind == GLITTER && age > 700 ? float(hash32(seed, uint32_t(i), age / 66) & 1) * 1.6f : 1.0f;
    if (glitter == 0)
      continue;
    for (int k = trail; k >= 0; k--)
      f.splat(x + dx * way[k], top + dy * way[k] + fall[k], color, light[k] * glitter);
  }
  return 0.5f * decay(float(age) / 350);
}

float shells(Frame &f, const ShellSky &sky, uint32_t seed, uint64_t now, int slots) {
  float light = 0;
  for (int s = 0; s < slots; s++) {
    const auto c = cycle_at(now, uint32_t(2800 + s * 230), uint32_t(s * 1090));
    light += shell(f, sky, seed + uint32_t(s) * 977, c.index, c.at);
  }
  return light;
}

}  // namespace fx
}  // namespace zilloscope
