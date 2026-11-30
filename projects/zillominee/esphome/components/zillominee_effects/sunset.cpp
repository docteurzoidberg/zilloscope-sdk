#include "sunset.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "kit.h"

namespace zillominee {

using namespace zilloscope;
using namespace kit;

namespace {

constexpr int kHorizon = 15;      // horizon row
constexpr float kCX = 17.5f;      // centre column
constexpr float kRadius = 6.5f;   // the sun's
constexpr int kSamples = 3;       // per LED and per axis
constexpr float kSub[kSamples] = {1.0f / 6, 0.5f, 5.0f / 6};

struct Stop {
  float at;
  Color c;
};
template <size_t N> Color palette(const Stop (&stops)[N], float v) {
  v = std::clamp(v, 0.0f, 1.0f);
  for (size_t i = 1; i < N; i++)
    if (v <= stops[i].at)
      return mix(stops[i - 1].c, stops[i].c, (v - stops[i - 1].at) / (stops[i].at - stops[i - 1].at));
  return stops[N - 1].c;
}
constexpr Stop kSky[] = {{0, rgb(6, 2, 24)}, {0.5f, rgb(44, 8, 74)}, {0.85f, rgb(96, 20, 96)}, {1, rgb(150, 40, 100)}};
constexpr Stop kNight[] = {{0, rgb(1, 1, 8)}, {0.6f, rgb(8, 4, 30)}, {1, rgb(30, 10, 50)}};
constexpr Stop kBody[] = {{0, rgb(255, 236, 110)}, {0.5f, rgb(255, 150, 60)}, {1, rgb(255, 50, 140)}};
constexpr Stop kSea[] = {{0, rgb(40, 8, 60)}, {1, rgb(6, 2, 24)}};

// Megazillo's two ranges, higher towards the sides: top row of each per column.
int far_top(int x) {
  const float e = std::fabs(float(x) + 0.5f - kCX) / kCX;
  return kHorizon - std::max(0, fx::round_js(e * (6.5f + 1.5f * sine(x * 8 + 77) + sine(x * 18 + 140))));
}
int near_top(int x) {
  const float e = std::max(0.0f, (std::fabs(float(x) + 0.5f - kCX) - 6) / 11.5f);
  return kHorizon - std::max(0, fx::round_js(e * (4.5f + sine(x * 12 + 140) + 0.7f * sine(x * 26 + 77))));
}

// The grid at a point below the horizon: depth z = 40 / rows below it; `roll` is how far it has come, 0 to 3.
Color grid_at(float px, float py, float roll) {
  const float z = 40 / (py - float(kHorizon)), wx = (px - kCX) * z / 8;
  // Far away the lines would merge: they fade out, down to a dim haze rather than black. At 0, the two rows under the
  // horizon were the background alone, (6, 0, 16), which a screen shows but the LEDs do not.
  const float fade = std::clamp(1.3f - z / 12, 0.15f, 1.0f);
  const float lz = wrapf(z + roll, 3), lx = wrapf(wx, 3);
  const bool line = fade > 0 && (std::min(lz, 3 - lz) < z * z / 80 || std::min(lx, 3 - lx) < z / 16);  // half a LED
  return line ? Color{255 * fade, 50 * fade, 10 + 200 * fade} : rgb(6, 0, 16);
}

// The sea at a point below the horizon, the sun's reflection broken into streaks (`glint`: 1 by day, 0 by night).
Color sea_at(float px, float py, float shimmer, float sway, uint64_t flicker, float glint) {
  const float r = (py - float(kHorizon)) / float(25 - kHorizon);
  const Color base = palette(kSea, r);
  const int row = int(std::floor(py * 2));
  const float half = 6 * (1 - r * 0.5f) * (0.6f + 0.4f * wave(float(row * 37) + shimmer));
  const float dx = std::fabs(px - kCX - 1.2f * wave(float(row * 53) + sway));
  if (glint <= 0 || dx >= half || (uint64_t(row) + flicker) % 3 == 0)
    return base;
  const Color streak = mix(palette(kBody, 0.3f + r * 0.7f), base, std::clamp(dx / half, 0.0f, 1.0f) * 0.7f + r * 0.3f);
  return mix(base, streak, glint);
}

}  // namespace

SunsetEffect::SunsetEffect(const Params &params)
    : pace_(uint32_t(std::max(1L, std::lround(param_float(params, "speed", 1.0f) * 1000)))),
      cycle_(param_text(params, "cycle", "false") == "true"),
      city_(param_text(params, "background", "mountains") == "city"),
      sea_(param_text(params, "foreground", "grid") == "sea") {}

void SunsetEffect::render(Canvas &canvas, uint32_t elapsed_ms, uint32_t, Rng &) {
  const uint64_t now = uint64_t(elapsed_ms) * pace_ / 1000;
  const int w = canvas.width(), h = canvas.height();
  light_.resize(size_t(w) * h * 3);
  Frame f(light_, w, h);

  // cycle: 0 with the sun up, 1 when it is down, over 90 s.
  const float dusk = cycle_ ? 0.5f - 0.5f * wave(float(now % 90000) * 256 / 90000 + 64) : 0;
  const float sun_y = 10 + dusk * 12, drift = float(now * 8 / 10 % 2500) / 1000;  // stripes drift down 0.8 row/s
  const float roll = float(now * 6 % 3000) / 1000;                                  // the grid: 6 units per second
  const float shimmer = float(now * 60 % 256000) / 1000, sway = float(now * 45 % 256000) / 1000;
  const uint64_t flicker = now * 3 / 1000;
  const float dim = 1 - 0.6f * dusk;

  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      float acc[3] = {0, 0, 0};
      for (float sy : kSub)
        for (float sx : kSub) {
          const float px = float(x) + sx, py = float(y) + sy;
          Color c;
          if (py < float(kHorizon)) {
            const float v = py / float(kHorizon);
            c = mix(palette(kSky, v), palette(kNight, v), dusk);
            const float dx = px - kCX, dy = py - sun_y, d = std::sqrt(dx * dx + dy * dy);
            const float o = py - (sun_y - 1);  // stripes from just above the middle down, thicker lower down
            const bool gap = o >= 0 && wrapf(o - drift, 2.5f) < std::min(1.3f, 0.5f + o / 6);
            if (d <= kRadius && !gap) {
              c = palette(kBody, (py - (sun_y - kRadius)) / (2 * kRadius));
            } else if (d > kRadius && d < kRadius + 4) {
              const float k = 1 - (d - kRadius) / 4, glow = 70 * k * k * (1 - dusk);
              c = {c.r + glow, c.g + glow * 0.35f, c.b + glow * 0.4f};
            }
          } else if (sea_) {
            c = sea_at(px, py, shimmer, sway, flicker, 1 - dusk);
            c = {c.r * dim, c.g * dim, c.b * dim};
          } else {
            c = grid_at(px, py, roll);
            c = {c.r * dim, c.g * dim, c.b * dim};
          }
          acc[0] += std::min(255.0f, c.r), acc[1] += std::min(255.0f, c.g), acc[2] += std::min(255.0f, c.b);
        }
      f.put(x, y, {acc[0] / 9, acc[1] / 9, acc[2] / 9});
    }

  // Stars, twinkling, brighter at night.
  const float twinkle = float(now * 90 % 256000) / 1000;
  for (int i = 0; i < 16; i++) {
    const float v = (60 + 50 * wave(hashf(i, 3) * 256 + twinkle)) * (0.6f + dusk);
    f.add(std::floor(hashf(i, 1) * float(w)), std::floor(hashf(i, 2) * 8), {v, v * 0.85f, v}, 1);
  }

  if (city_) {
    // A skyline, lower in the middle so the sun shows; windows on every other floor, each changing every 4 s.
    int x = 0;
    for (int b = 0; x < w; b++) {
      const int bw = 3 + int(hashf(b, 1) * 4);
      const bool middle = std::fabs(float(x) + float(bw) / 2 - kCX) < 8;
      const int bh = 3 + int(hashf(b, 2) * (middle ? 6 : 9));
      for (int i = x; i < std::min(w, x + bw); i++)
        for (int y = kHorizon - bh; y < kHorizon; y++) {
          const int wy = kHorizon - 1 - y, wi = i - x;
          const bool window = wi > 0 && wi < bw - 1 && wy % 2 == 1 && y > kHorizon - bh;
          const uint64_t slot = (now + uint64_t(hashf(b, wi * 7 + wy) * 4000)) / 4000;
          const bool lit = window && hashf(b * 97 + wi * 13 + wy, int(slot)) < 0.45f;
          f.set(float(i), float(y), lit ? rgb(255, 190, 90) : y == kHorizon - bh ? rgb(90, 30, 110) : rgb(14, 4, 26));
        }
      x += bw + (hashf(b, 3) < 0.3f ? 1 : 0);
    }
  } else {
    for (int x = 0; x < w; x++) {
      const int top = far_top(x), front = near_top(x);
      for (int y = top; y < kHorizon; y++)
        f.set(float(x), float(y), y == top ? rgb(140, 45, 120) : rgb(40, 10, 64));
      for (int y = front; y < kHorizon; y++)
        f.set(float(x), float(y), y == front ? rgb(80, 22, 80) : rgb(16, 3, 30));
    }
  }
  for (int x = 0; x < w; x++)
    f.set(float(x), float(kHorizon), sea_ ? rgb(255, 110, 150) : rgb(255, 130, 170));
  f.out(canvas);
}

void register_sunset(zilloscope::Registry &registry) {
  registry.effects().add("sunset", [](const zilloscope::Params &params, zilloscope::Registry &) {
    return std::unique_ptr<zilloscope::Effect>(new SunsetEffect(params));
  });
}

}  // namespace zillominee
