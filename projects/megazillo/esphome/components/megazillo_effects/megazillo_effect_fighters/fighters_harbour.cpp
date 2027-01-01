#include "../zilloscope_fx/hot.h"

#include "fighters_planes.h"

namespace megazillo {
namespace fighters {

using namespace zilloscope;

namespace {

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

}  // namespace

void draw_harbour(const View &view) {
  Pen &pen = view.pen;
  const uint64_t now = view.now;
  const int cam = view.cam;
  slide(view, kHarbourPlanes[0]);
  for (int i = 0; i < 46; i++) {  // glints on the water, nearer and longer toward the quay
    if (fx::isin(fx::turn(now, 4267) + i * 53) <= 0)
      continue;
    const int y = 34 + grain(i, 1, 16);
    const float deep = float(y - 30) / 20.0f;
    const float x = fx::wrapf(float(grain(i, 2, 240)) - float(cam) * (0.15f + 0.4f * deep) + float(now % 120000) * 0.002f, 240.0f) - 20.0f;
    pen.rect(fx::pen::round(x), y, 2 + fx::pen::round(4.0f * deep), 1, x > 96 && x < 140 ? Rgb(255, 220, 150) : Rgb(206, 106, 112));
  }
  slide(view, kHarbourPlanes[1]);
  {  // the near clouds drift, there and back
    const int drift = int(now % 170667 * 256 / 170667);
    slide(view, kHarbourPlanes[2], fx::min(kRoam, fx::max(0, cam / 2 + (drift < 128 ? drift : 255 - drift) / 2)));
  }
  slide(view, kHarbourPlanes[3]);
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
  boat(pen, view.canvas, 70 - cam * 2 / 5, 36 + bob, {170, 54, 58}, {232, 110, 90});
  boat(pen, view.canvas, 196 - cam * 2 / 5, 37 + other, {50, 112, 128}, {110, 190, 186});
  slide(view, kHarbourPlanes[4]);
  for (int i = 0; i < 15; i++)
    if (i % 5 != 2)
      onlooker(view, 12 + i * 18 + grain(i, 8, 7) - cam * 184 / 256, 53, fx::hash_xy(uint32_t(i), 77) >> 4, 210);
  ground(view, [](int y, float deep) {
    const Rgb c = fx::pen::mixed({112, 62, 66}, {176, 110, 84}, deep);
    return [=, of = -1, grainy = 0](int place, int) mutable {
      const int board = place / 24, in = place % 24;
      if (place >> 2 != of) {
        of = place >> 2;
        grainy = 230 + grain(board, 6, 4) * 15 - (grain(of, y * 3 + board, 7) == 0 ? 26 : 0);
      }
      return lit(c, y == kEdge ? 346 : in == 0 ? 115 : in == 1 ? 297 : grainy);
    };
  });
}

void front_harbour(const View &view) {
  Pen &pen = view.pen;
  for (int i = 0; i < 2; i++) {  // bollards, nearer than the fighters
    const int x = 40 + i * 230 - view.cam * 346 / 256;
    pen.rect(x, 53, 8, 11, {34, 18, 44});
    pen.rect(x - 1, 52, 10, 2, {72, 40, 64});
    pen.rect(x + 1, 55, 1, 9, {92, 54, 74});
  }
}

}  // namespace fighters
}  // namespace megazillo
