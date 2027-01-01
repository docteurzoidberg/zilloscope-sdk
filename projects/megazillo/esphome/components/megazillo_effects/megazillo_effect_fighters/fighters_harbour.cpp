#include "../zilloscope_fx/hot.h"

#include "fighters_places.h"

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {
namespace fighters {

using namespace zilloscope;

namespace {

int grain(int x, int y, int n) { return int((fx::hash_xy(uint32_t(x), uint32_t(y)) >> 8) % uint32_t(n)); }
Rgb lit(Rgb c, int k) {  // k: 256ths, beyond 256 too
  return Rgb(fx::pen::byte(c.r * k >> 8), fx::pen::byte(c.g * k >> 8), fx::pen::byte(c.b * k >> 8));
}

void slide(Pen &pen, const Plane &plane, int cam) {
  const int from = (cam * plane.slide + 128) >> 8;
  for (int j = 0; j < plane.h; j++) {
    const uint8_t *cell = plane.cells + j * plane.w + from;
    uint8_t *q = pen.row(plane.top + j);
    if (plane.full) {
      for (int x = 0; x < Pen::kWidth; x++, q += 3)
        fx::write(q, plane.colors[cell[x]]);
    } else {
      for (int x = 0; x < Pen::kWidth; x++, q += 3)
        if (cell[x])
          fx::write(q, plane.colors[cell[x]]);
    }
  }
}

constexpr Rgb kCoats[6] = {{150, 54, 66}, {54, 92, 140}, {70, 122, 86}, {168, 120, 50}, {112, 66, 130}, {172, 168, 160}};
constexpr Rgb kFaces[4] = {{226, 160, 118}, {168, 104, 74}, {112, 68, 52}, {244, 194, 152}};
constexpr Rgb kHairs[4] = {{44, 26, 34}, {110, 56, 28}, {188, 140, 66}, {150, 148, 156}};
constexpr Rgb kLegs{24, 20, 40};

// Someone who watches, 12 pixels tall: bounces, arms up after a blow.
void onlooker(Pen &pen, int x, int y, uint32_t who, uint64_t now, bool cheer, int k) {
  if (x < -5 || x > Pen::kWidth + 4)
    return;
  const Rgb coat = lit(kCoats[who % 6], k), skin = lit(kFaces[(who >> 3) % 4], k), hair = lit(kHairs[(who >> 5) % 4], k);
  const int up = cheer ? fx::pen::round(2.0f * std::fabs(fx::wave(float(now % 609 * 256) / 609.0f + float(who % 256) * 31)))
                       : fx::pen::round(0.5f + 0.5f * fx::wave(float(now % 2327 * 256) / 2327.0f + float(who % 256) * 47));
  y -= up;
  pen.rect(x - 2, y - 3, 2, 3 + up, kLegs);
  pen.rect(x + 1, y - 3, 2, 3 + up, kLegs);
  pen.rect(x - 2, y - 8, 5, 6, coat);
  pen.rect(x + 2, y - 8, 1, 6, lit(coat, 154));
  pen.rect(x - 2, y - 8, 4, 1, lit(coat, 346));
  pen.rect(x - 1, y - 12, 3, 4, skin);
  pen.rect(x - 1, y - 13, 3, 2, hair);
  pen.rect(who & 1 ? x - 2 : x + 2, y - 12, 1, 2, hair);
  if (cheer) {
    pen.rect(x - 3, y - 12, 1, 5, coat);
    pen.rect(x + 3, y - 12, 1, 5, lit(coat, 205));
    pen.put(x - 3, y - 13, skin);
    pen.put(x + 3, y - 13, skin);
  } else {
    pen.rect(x - 3, y - 7, 1, 4, lit(coat, 205));
    pen.rect(x + 3, y - 7, 1, 4, lit(coat, 154));
  }
}

void boat(Pen &pen, Canvas &canvas, int x, int y, Rgb hull, Rgb light) {
  constexpr Rgb kRope{84, 48, 70}, kLamp{255, 214, 110};
  for (int j = 0; j < 6; j++)
    pen.rect(x - 16 + j, y + j, 33 - 2 * j, 1, j ? lit(hull, 256 - j * 26) : light);
  pen.rect(x - 9, y - 6, 11, 6, {226, 210, 196});
  pen.rect(x + 1, y - 6, 1, 6, {150, 126, 140});
  pen.rect(x - 10, y - 7, 13, 1, {110, 60, 80});
  pen.rect(x - 7, y - 4, 3, 2, kLamp);
  pen.rect(x - 2, y - 4, 2, 2, kLamp);
  canvas.line(x + 7, y - 20, x + 7, y - 1, kRope);
  canvas.line(x + 7, y - 20, x + 16, y - 1, kRope);
  canvas.line(x + 7, y - 20, x - 9, y - 7, kRope);
  pen.rect(x + 8, y - 20, 4, 2, light);
}

void ground(Pen &pen, int cam) {
  for (int y = kEdge; y < Pen::kHeight; y++) {
    const float near = 0.62f + 0.38f * float(y - kEdge) / float(kGround - kEdge), deep = float(y - kEdge) / float(64 - kEdge);
    const Rgb c = fx::pen::mixed({112, 62, 66}, {176, 110, 84}, deep);
    // the place of the world under a pixel, in 65536ths
    const int step = int(65536.0f / near);
    int at = (cam + 96) * 65536 - 96 * step;
    uint8_t *q = pen.row(y);
    int of = -1000, grainy = 0;
    for (int x = 0; x < Pen::kWidth; x++, at += step, q += 3) {
      const int place = (at >> 16) + 240, board = place / 24, in = place % 24;
      if (place >> 2 != of) {
        of = place >> 2;
        grainy = 230 + grain(board, 6, 4) * 15 - (grain(of, y * 3 + board, 7) == 0 ? 26 : 0);
      }
      Pen::write(q, lit(c, y == kEdge ? 346 : in == 0 ? 115 : in == 1 ? 297 : grainy));
    }
  }
}

}  // namespace

void draw_harbour(Pen &pen, Canvas &canvas, uint64_t now, int cam, bool cheer) {
  slide(pen, kHarbourPlanes[0], cam);
  for (int i = 0; i < 46; i++) {  // glints on the water, nearer and longer toward the quay
    if (fx::isin(fx::turn(now, 4267) + i * 53) <= 0)
      continue;
    const int y = 34 + grain(i, 1, 16);
    const float deep = float(y - 30) / 20.0f;
    const float x = fx::wrapf(float(grain(i, 2, 240)) - float(cam) * (0.15f + 0.4f * deep) + float(now % 120000) * 0.002f, 240.0f) - 20.0f;
    pen.rect(fx::pen::round(x), y, 2 + fx::pen::round(4.0f * deep), 1, x > 96 && x < 140 ? Rgb(255, 220, 150) : Rgb(206, 106, 112));
  }
  slide(pen, kHarbourPlanes[1], cam);
  {  // the near clouds drift, there and back
    const int drift = int(now % 170667 * 256 / 170667);
    slide(pen, kHarbourPlanes[2], fx::min(kRoam, fx::max(0, cam / 2 + (drift < 128 ? drift : 255 - drift) / 2)));
  }
  slide(pen, kHarbourPlanes[3], cam);
  {  // the beam of the lighthouse
    const float side = fx::sin_phase(now, 10667);
    const int from = 46 - cam / 5, way = side < 0 ? -1 : 1, reach = int(std::fabs(side) * 90.0f);
    for (int i = 0; i < reach; i++) {
      const int k = 77 * (92 - i) / 92, half = 1 + i / 25;
      for (int j = -half; j <= half; j++)
        pen.add(from + way * (i + 3), 7 + j, {255, 220, 150}, k);
    }
  }
  const int bob = fx::pen::round(0.8f * fx::sin_phase(now, 5120)), other = fx::pen::round(0.8f * fx::cos_phase(now, 5565));
  boat(pen, canvas, 70 - cam * 2 / 5, 36 + bob, {170, 54, 58}, {232, 110, 90});
  boat(pen, canvas, 196 - cam * 2 / 5, 37 + other, {50, 112, 128}, {110, 190, 186});
  slide(pen, kHarbourPlanes[4], cam);
  for (int i = 0; i < 15; i++)
    if (i % 5 != 2)
      onlooker(pen, 12 + i * 18 + grain(i, 8, 7) - cam * 184 / 256, 53, fx::hash_xy(uint32_t(i), 77) >> 4, now, cheer, 210);
  ground(pen, cam);
}

void draw_harbour_front(Pen &pen, int cam) {
  for (int i = 0; i < 2; i++) {  // bollards, nearer than the fighters
    const int x = 40 + i * 230 - cam * 346 / 256;
    pen.rect(x, 53, 8, 11, {34, 18, 44});
    pen.rect(x - 1, 52, 10, 2, {72, 40, 64});
    pen.rect(x + 1, 55, 1, 9, {92, 54, 74});
  }
}

}  // namespace fighters
}  // namespace megazillo
