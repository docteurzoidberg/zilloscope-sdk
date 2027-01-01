#include "../zilloscope_fx/hot.h"

// The greenhouse in the morning, the observatory in the snow, and the hall of the aquarium.
#include <cstdlib>

#include "fighters_planes.h"

namespace megazillo {
namespace fighters {

using namespace zilloscope;
using fx::pen::round;

namespace {

constexpr Rgb kWhite{255, 255, 255};

void fish(Pen &pen, int x, int y, bool left, Rgb c, int size, uint64_t now) {
  const int way = left ? -1 : 1, wag = int((now / 125 + uint32_t(x + 64)) & 1);
  for (int i = -size; i <= size; i++) {
    const int h = ((size * size - i * i) * 141 / size + 128) >> 8;
    pen.rect(x + i, y - h, 1, 2 * h + 1, i % 3 == 0 ? lit(c, 184) : c);
  }
  pen.rect(x - way * (size + 1), y - 1 - wag, 1, 3 + wag, c);
  pen.rect(x - way * (size + 2), y - 2, 1, 5, lit(c, 205));
  pen.put(x + way * (size - 1), y - (size > 3 ? 1 : 0), {10, 16, 40});
}

// A whale far away: crosses in a minute.
void whale(Pen &pen, int cam, uint64_t now) {
  constexpr Rgb kBack{16, 54, 110}, kBelly{120, 176, 210}, kFin{14, 48, 100};
  const float x = gone(now, 7000, 420) - 90 - float(cam) * 0.08f, swim = angle(now, 12), tail = fx::wave(angle(now, 30));
  for (int i = -42; i < 46; i++) {
    const int px = round(x + float(i));
    if (px < 0 || px >= Pen::kWidth)
      continue;
    const float u = float(i + 42) / 88, full = u * 1.25f < 1 ? u * 1.25f : 1.0f, thin = 1 - u;
    const float h = 10 * fx::wave((full * 2.2f + 0.25f) * 40.7437f) * (u < 0.12f ? 0.25f + u * 6 : 1.0f);
    const float middle = 17 + 2 * fx::wave(swim + float(i)) + thin * thin * thin * 4 * tail;
    const int bottom = fx::pen::floor(middle + h * 0.6f);
    for (int y = round(middle - h * 0.7f); y <= bottom; y++)
      pen.mix(px, y, float(y) > middle + h * 0.15f ? kBelly : kBack, 184);
  }
  const float fluke = 0.8f * fx::wave(angle(now, 30) + 50);
  for (int i = 0; i < 9; i++)
    for (int j = 0; j < 3; j++) {
      pen.mix(round(x + float(12 - i)), round(24 + float(i) * 0.9f) + j, kFin, 205);
      pen.mix(round(x - float(43 + i)), round(17 + float(i) * fluke) + j, kBack, 184);
    }
  pen.rect(round(x + 36), 17, 2, 1, kWhite);
}

}  // namespace

void draw_greenhouse(const View &view) {
  Pen &pen = view.pen;
  const uint64_t now = view.now;
  const int cam = view.cam;
  for (const Plane &plane : kGreenhousePlanes)
    slide(view, plane);
  for (int i = 0; i < 10; i++)
    if (i % 4 != 3)
      onlooker(view, 10 + i * 27 + grain(i, 13, 8) - cam * 200 / 256, 54, fx::hash_xy(uint32_t(i), 91) >> 4, 256);
  constexpr Rgb kWings[3] = {{255, 170, 50}, {120, 130, 255}, {255, 250, 220}};
  const float across = angle(now, 11), up = angle(now, 23);
  for (int i = 0; i < 7; i++) {  // butterflies
    const int x = round(fx::wrapf(float(grain(i, 14, 300)) + 26 * fx::wave(across + float(i * 50)) - float(cam) * 0.6f, 220.0f)) - 14;
    const int y = round(24 + 11 * fx::wave(up + float(i * 70))), open = int((now * 9 / 1000 + uint32_t(i)) & 1);
    pen.rect(x, y, 1, 2, {50, 30, 50});
    pen.rect(x - 1 - open, y - 1, 1 + open, 2, kWings[i % 3]);
    pen.rect(x + 1, y - 1, 1 + open, 2, kWings[i % 3]);
  }
  for (int n = 0; n < 3; n++)  // the sun through the panes
    for (int y = 4; y < kEdge; y++) {
      const int x = round(float(40 + n * 78) - float(cam) * 0.3f - float(y) * 0.55f);
      for (int i = 0; i < 12; i++)
        pen.mix(x + i, y, {255, 250, 200}, 33);
    }
  ground(view, [](int y, float deep) {  // slabs, grass between them
    const int row = y < 54 ? 0 : y < 58 ? 1 : 2;
    const Rgb c = fx::pen::mixed({138, 138, 118}, {206, 196, 164}, deep);
    return [=](int place, int) {
      const int at = place + row * 17;
      if (at % 26 < 2 || y == 54 || y == 58)
        return grain(place, y, 3) ? Rgb(72, 124, 66) : Rgb(104, 156, 74);
      return lit(c, y == kEdge ? 294 : 230 + grain(at / 26, row, 4) * 13 - (grain(place >> 1, y, 9) == 0 ? 26 : 0));
    };
  });
}

void front_greenhouse(const View &view) {  // leaves, near
  const float sway = angle(view.now, 30);
  for (int n = 0; n < 2; n++) {
    const float x = float(n ? 268 : 4) - float(view.cam) * 1.35f;
    if (x < -20 || x > Pen::kWidth + 20)
      continue;
    for (int i = 0; i < 6; i++) {
      const float turn = (-2.7f + float(i) * 0.44f) * 40.7437f, dx = fx::cowave(turn), dy = fx::wave(turn), s = fx::wave(sway + float(i * 20));
      for (int k = 0; k < 13; k++) {
        const float u = float(k) / 13;
        const int w = round(1.8f * fx::wave(u * 122.23f));
        view.pen.rect(round(x + dx * float(k) + s * u), round(65 + dy * float(k) + u * u * 5) - w, 1, 2 * w + 1, {14, 62, 52});
      }
    }
  }
}

void draw_observatory(const View &view) {
  Pen &pen = view.pen;
  const uint64_t now = view.now;
  const int cam = view.cam;
  slide(view, kObservatoryPlanes[0]);
  const float a = angle(now, 9), b = angle(now, 14), c = angle(now, 30);
  for (int n = 0; n < 2; n++)  // northern lights
    for (int x = 0; x < Pen::kWidth; x++) {
      const float at = float(x) + float(cam) * 0.05f;
      const int foot = round(float(13 + n * 7) + 5 * fx::wave(at * 1.3f + a + float(n * 90)) + 2 * fx::wave(at * 3.1f - b));
      const int k = int(179 * (0.5f + 0.3f * fx::wave(at * 4.3f + c + float(n * 60))));
      for (int j = 0; j < 12; j++)
        pen.add(x, foot - j, n ? Rgb(70, 60, 190) : Rgb(30, 200, 130), k * (12 - j) / 12);
    }
  slide(view, kObservatoryPlanes[1]);
  slide(view, kObservatoryPlanes[2]);
  pen.glow(117 - float(cam) * 0.3f, 40, 20, {130, 84, 30}, 0.35f);
  slide(view, kObservatoryPlanes[3]);
  for (int i = 0; i < 11; i++)
    if (i % 4 != 1)
      onlooker(view, 8 + i * 25 + grain(i, 19, 8) - cam * 189 / 256, 53, fx::hash_xy(uint32_t(i), 15) >> 4, 243);
  for (int n = 0; n < 2; n++) {  // lamp posts
    const int x = (n ? 208 : 34) - cam * 218 / 256;
    pen.rect(x, 32, 2, 21, {44, 40, 66});
    pen.rect(x - 2, 27, 6, 6, {255, 226, 140});
    pen.rect(x - 3, 26, 8, 1, {70, 64, 96});
    pen.rect(x - 2, 25, 6, 1, {226, 236, 252});
    pen.glow(float(x + 1), 30, 17, {170, 110, 40}, 0.55f);
  }
  ground(view, [](int y, float deep) {
    const Rgb snow = fx::pen::mixed({136, 160, 212}, {224, 234, 250}, deep);
    return [=, of = -1, k = 0](int place, int) mutable {
      if (place >> 2 != of) {
        of = place >> 2;
        const int s = grain(of, y * 5, 9);
        k = y == kEdge ? 276 : s == 0 ? 215 : s == 1 ? 269 : 246 + int(7.7f * fx::isin(place * 5 + y * 20));
      }
      return lit(snow, k);
    };
  });
}

void front_observatory(const View &view) {  // snow
  const uint64_t now = view.now;
  for (int i = 0; i < 54; i++) {
    const int deep = 6 + grain(i, 1, 10);  // tenths
    const float z = float(deep) * 0.1f, sway = 7 * fx::wave(angle(now, 2 * deep) + float(i * 31));
    const int x = round(fx::wrapf(float(grain(i, 2, 230)) - float(view.cam) * z + sway - gone(now, 7000, 230), 230.0f)) - 18;
    const int y = round(fx::wrapf(float(grain(i, 3, 76)) + gone(now, uint32_t(1500 * deep), 76), 76.0f)) - 6;
    view.pen.mix(x, y, kWhite, 128 + deep * 6);
    if (deep > 13)
      view.pen.mix(x + 1, y, kWhite, 154);
  }
}

void draw_aquarium(const View &view) {
  Pen &pen = view.pen;
  const uint64_t now = view.now;
  const int cam = view.cam;
  slide(view, kAquariumPlanes[0]);
  const float shine = angle(now, 20), drift = angle(now, 6);
  for (int n = 0; n < 6; n++) {  // light from the surface
    const int k = fx::part256(0.1f + 0.07f * fx::wave(shine + float(n * 70)));
    const float from = float(n * 38) + 6 * fx::wave(drift + float(n * 40)) - float(cam) * 0.05f;
    for (int y = 0; y < 44; y++) {
      const int x = round(from - float(y) * 0.4f), wide = 9 + (y + 9) / 10;
      for (int i = 0; i < wide; i++)
        pen.mix(x + i, y, {190, 255, 250}, k);
    }
  }
  whale(pen, cam, now);
  slide(view, kAquariumPlanes[1]);
  constexpr Rgb kFish[4] = {{255, 150, 50}, {255, 226, 90}, {120, 230, 240}, {246, 110, 150}};
  const float bob = angle(now, 28);
  for (int i = 0; i < 17; i++) {
    const bool left = i & 1;
    const float way = gone(now, uint32_t(5 + grain(i, 1, 9)) * 1000, 240);
    const float x = fx::wrapf(float(grain(i, 2, 240)) + (left ? -way : way) - float(cam) * 0.2f, 240.0f) - 20;
    fish(pen, round(x), round(float(12 + grain(i, 3, 26)) + 2 * fx::wave(bob + float(i * 40))), left, kFish[i % 4], i % 5 == 0 ? 5 : i % 3 == 0 ? 3 : 2, now);
  }
  for (int i = 0; i < 20; i++) {  // bubbles
    const float a = fx::wrapf(gone(now, 160, 1) + float(grain(i, 6, 100)) * 0.01f, 1.0f);
    pen.mix(round(float(grain(i >> 2, 7, 230)) + 2 * fx::wave(a * 900 + float(i * 40)) - float(cam) * 0.16f), round(42 - a * 44), {220, 255, 255}, 192);
  }
  slide(view, kAquariumPlanes[2]);
  for (int i = 0; i < 12; i++)
    if (i % 5 != 3)
      onlooker(view, 14 + i * 23 + grain(i, 23, 8) - cam * 184 / 256, 54, fx::hash_xy(uint32_t(i), 67) >> 4, 184);
  const int one = fx::turn(now, 6400), two = fx::turn(now, 7758);
  ground(view, [&](int y, float deep) {  // slabs, the light of the water moving over them
    const int row = y < 54 ? 0 : y < 58 ? 1 : 2;
    const Rgb dark = fx::pen::mixed({34, 42, 86}, {52, 62, 112}, deep), pale = fx::pen::mixed({58, 70, 116}, {98, 112, 158}, deep);
    const Rgb water{110, 220, 230}, wet_dark = fx::pen::mixed(dark, water, 0.5f), wet_pale = fx::pen::mixed(pale, water, 0.5f);
    return [=](int place, int) {
      if (y == kEdge)
        return Rgb(236, 190, 110);
      const bool odd = ((place >> 4) + row) & 1;
      const bool wet = fx::isin(place * 5 + y * 23 + one) + fx::isin((place * 845 >> 8) - y * 31 - two) > 1.15f;
      return odd ? (wet ? wet_dark : dark) : wet ? wet_pale : pale;
    };
  });
}

}  // namespace fighters
}  // namespace megazillo
