#include "../zilloscope_fx/hot.h"

// The glassworks with its three ovens, and the night market under the rain.
#include <cstdlib>

#include "fighters_planes.h"

namespace megazillo {
namespace fighters {

using namespace zilloscope;
using fx::pen::round;

namespace {
constexpr Rgb kWhite{255, 255, 255};
}

void draw_glassworks(const View &view) {
  constexpr int kOvens[3] = {30, 126, 222};
  Pen &pen = view.pen;
  const uint64_t now = view.now;
  const int cam = view.cam;
  for (const Plane &plane : kGlassworksPlanes)
    slide(view, plane);
  int lights[3], count = 0;
  const float fast = angle(now, 340), slow = angle(now, 210), breath = angle(now, 190);
  for (int n = 0; n < 3; n++) {
    const int at = kOvens[n] - ((cam * 179 + 128) >> 8);
    if (at < -40 || at > Pen::kWidth + 40)
      continue;
    for (int x = -7; x <= 7; x++) {
      const float flame = 7 + 2.4f * fx::wave(fast + float(x * 31 + n * 80)) + 2 * fx::wave(slow - float(x * 47));
      const int top = round(flame) - (std::abs(x) >> 1);
      for (int j = 0; j < top; j++)
        pen.put(at + x, 48 - j, j * 20 < top * 7 ? Rgb(255, 246, 180) : j * 10 < top * 7 ? Rgb(255, 176, 50) : Rgb(236, 84, 24));
    }
    pen.glow(float(at), 43, 24 + 2 * fx::wave(breath + float(n * 70)), {170, 62, 12}, 0.6f);
    lights[count++] = at;
  }
  for (int i = 0; i < 9; i++)
    if (i % 3 != 1)
      onlooker(view, 54 + i * 20 - cam * 200 / 256, 53, fx::hash_xy(uint32_t(i), 31) >> 4, 205);
  for (int i = 0; i < 18; i++) {  // sparks go up
    const float a = fx::wrapf(gone(now, 350, 1) + float(grain(i, 3, 100)) * 0.01f, 1.0f);
    const float x = float(kOvens[i % 3]) - float(cam) * 0.7f + 10 * fx::wave(a * 150 + float(i * 60)) + float((i % 7 - 3) * 2);
    pen.add(round(x), round(44 - a * 42), {255, 170, 60}, fx::min(256, fx::part256((1 - a) * 1.1f)));
  }
  for (int i = 0; i < 4; i++) {  // chains hang from the beam
    const float x = float(34 + i * 88) - float(cam) * 0.9f, sway = 4.5f * fx::wave(angle(now, 36) + float(i * 77));
    for (int y = 0; y < 15 + i % 2 * 6; y++) {
      const float u = float(y) * 0.05f;
      pen.rect(round(x + sway * u * u), y, y % 3 ? 1 : 2, 1, y % 3 ? Rgb(88, 84, 108) : Rgb(150, 146, 170));
    }
  }
  ground(view, [&](int y, float deep) {
    const int row = y < 54 ? 0 : y < 58 ? 1 : 2, fall = int(256.0f / (22 + deep * 16)), strength = int(256 * (0.9f - deep * 0.4f));
    const Rgb c = fx::pen::mixed({62, 46, 66}, {112, 88, 104}, deep);
    return [=, &lights](int place, int x) {
      const int tile = (place + row * 13) % 28;
      const int k = y == kEdge ? 384 : tile == 0 || y == 54 || y == 58 ? 141 : tile == 1 ? 294 : 236 + grain((place + row * 13) / 28, row, 4) * 18;
      int glow = 0;
      for (int i = 0; i < count; i++)
        glow = fx::max(glow, 256 - std::abs(x - lights[i]) * fall);
      glow = glow * strength >> 8;
      return Rgb(fx::pen::byte((c.r + (120 * glow >> 8)) * k >> 8), fx::pen::byte((c.g + (46 * glow >> 8)) * k >> 8),
                 fx::pen::byte((c.b * k + 6 * glow) >> 8));
    };
  });
}

void draw_market(const View &view) {
  Pen &pen = view.pen;
  const uint64_t now = view.now;
  const int cam = view.cam;
  for (int i = 0; i < 3; i++)
    slide(view, kMarketPlanes[i]);
  const int train = round(-130 + float(now % 17000) * 0.046f - float(cam) * 0.42f);  // it goes by every 17 s
  if (train < Pen::kWidth)
    for (int n = 0; n < 2; n++) {
      const int x = train + n * 52;
      pen.rect(x + 1, 12, 48, 1, {110, 40, 70});
      pen.rect(x, 13, 50, 12, {196, 60, 76});
      pen.rect(x, 13, 50, 1, {255, 150, 130});
      pen.rect(x, 21, 50, 2, {246, 220, 190});
      pen.rect(x, 24, 50, 1, {70, 26, 54});
      for (int i = 0; i < 6; i++) {
        pen.rect(x + 3 + i * 8, 15, 5, 5, {255, 232, 160});
        if (grain(i, n + 60, 3))
          pen.rect(x + 4 + i * 8, 17, 2, 3, {112, 62, 70});
      }
    }
  slide(view, kMarketPlanes[3]);
  slide(view, kMarketPlanes[4]);
  for (int i = 0; i < 5; i++) {
    const int x = 25 + i * 58 - cam * 179 / 256;
    pen.glow(float(x), 37, 15, {190, 110, 40}, 0.45f);
    pen.rect(x - 1, 35, 3, 2, {255, 240, 180});
  }
  constexpr Rgb kLamps[3] = {{255, 110, 70}, {255, 206, 90}, {110, 220, 200}};
  constexpr float kSag[6] = {5, 2.222f, 0.556f, 0, 0.556f, 2.222f};
  const float sway = angle(now, 40);
  for (int i = 0; i < 24; i++) {  // a string of lamps, over the stalls
    const int x = i * 12 - cam * 218 / 256, y = round(25 - kSag[i % 6] + 0.7f * fx::wave(sway + float(i * 30)));
    if (x > Pen::kWidth + 6 || x < -18)
      continue;
    view.canvas.line(x, y - 1, x + 12, round(25 - kSag[(i + 1) % 6]) - 1, {70, 50, 90});
    if (i % 6) {
      pen.glow(float(x + 1), float(y + 1), 5, kLamps[i % 3], 0.4f);
      pen.rect(x, y, 3, 3, kLamps[i % 3]);
      pen.put(x, y, kWhite);
    }
  }
  for (int i = 0; i < 17; i++)
    if (i % 6 != 4)
      onlooker(view, 2 + i * 17 + grain(i, 12, 6) - cam * 200 / 256, 53, fx::hash_xy(uint32_t(i), 55) >> 4, 230);
  const float ripple = angle(now, 160);
  ground(view, [&](int y, float deep) {  // wet: the picture above comes back in it
    const Rgb c = fx::pen::mixed({38, 32, 62}, {66, 56, 92}, deep);
    const uint8_t *above = pen.row(fx::max(0, 2 * kEdge - 2 - y - round(deep * 14)));
    const int shift = round(1.2f * fx::wave(float(y * 50) + ripple));
    return [=, of = -1, wet = 0](int place, int x) mutable {
      if (place >> 3 != of) {
        of = place >> 3;
        wet = grain(of, (y >> 1) + 7, 5) > 1 ? 128 : 61;
      }
      const int k = y == kEdge ? 435 : place % 30 == 0 || y == 55 ? 179 : 256;
      const uint8_t *f = above + fx::min(Pen::kWidth - 1, fx::max(0, x + shift)) * 3;
      return Rgb(fx::pen::byte((c.r * k + f[0] * wet) >> 8), fx::pen::byte((c.g * k + f[1] * wet) >> 8),
                 fx::pen::byte((c.b * k + f[2] * wet) >> 8));
    };
  });
}

void front_market(const View &view) {  // rain
  for (int i = 0; i < 26; i++) {
    const float a = fx::wrapf(gone(view.now, uint32_t(2200 + grain(i, 1, 10) * 100), 1) + float(grain(i, 2, 100)) * 0.01f, 1.0f);
    const int x = round(fx::wrapf(float(grain(i, 4, 220)) - float(view.cam) * 1.1f - a * 9, 220.0f)) - 10, y = round(a * 70) - 6;
    for (int j = 0; j < 5; j++)
      view.pen.mix(j < 2 ? x : x - 1, y + j, {170, 180, 230}, 90);
  }
}

}  // namespace fighters
}  // namespace megazillo
