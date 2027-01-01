#include "../zilloscope_fx/hot.h"

#include "fighters_places.h"

#include <cmath>

namespace megazillo {
namespace fighters {

using namespace zilloscope;

const Place kPlacesInTurn[kPlaces] = {
    {"harbour", draw_harbour, front_harbour, {18, 8, 34}},
    {"glassworks", draw_glassworks, nullptr, {14, 6, 22}},
    {"market", draw_market, front_market, {10, 6, 28}},
    {"greenhouse", draw_greenhouse, front_greenhouse, {40, 50, 50}},
    {"observatory", draw_observatory, front_observatory, {70, 88, 150}},
    {"aquarium", draw_aquarium, nullptr, {8, 12, 40}},
};

void slide(const View &view, const Plane &plane, int cam) {
  const int from = (cam * plane.slide + 128) >> 8;
  for (int j = 0; j < plane.h; j++) {
    const uint8_t *cell = plane.cells + j * plane.w + from;
    uint8_t *q = view.pen.row(plane.top + j);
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

namespace {
constexpr Rgb kCoats[6] = {{150, 54, 66}, {54, 92, 140}, {70, 122, 86}, {168, 120, 50}, {112, 66, 130}, {172, 168, 160}};
constexpr Rgb kFaces[4] = {{226, 160, 118}, {168, 104, 74}, {112, 68, 52}, {244, 194, 152}};
constexpr Rgb kHairs[4] = {{44, 26, 34}, {110, 56, 28}, {188, 140, 66}, {150, 148, 156}};
constexpr Rgb kLegs{24, 20, 40};
}  // namespace

void onlooker(const View &view, int x, int y, uint32_t who, int k) {
  if (x < -5 || x > Pen::kWidth + 4)
    return;
  Pen &pen = view.pen;
  const Rgb coat = lit(kCoats[who % 6], k), skin = lit(kFaces[(who >> 3) % 4], k), hair = lit(kHairs[(who >> 5) % 4], k);
  const float own = float(who % 256);
  const int up = view.cheer ? fx::pen::round(2.0f * std::fabs(fx::wave(angle(view.now, 420) + own * 31)))
                            : fx::pen::round(0.5f + 0.5f * fx::wave(angle(view.now, 110) + own * 47));
  y -= up;
  pen.rect(x - 2, y - 3, 2, 3 + up, kLegs);
  pen.rect(x + 1, y - 3, 2, 3 + up, kLegs);
  pen.rect(x - 2, y - 8, 5, 6, coat);
  pen.rect(x + 2, y - 8, 1, 6, lit(coat, 154));
  pen.rect(x - 2, y - 8, 4, 1, lit(coat, 346));
  pen.rect(x - 1, y - 12, 3, 4, skin);
  pen.rect(x - 1, y - 13, 3, 2, hair);
  pen.rect(who & 1 ? x - 2 : x + 2, y - 12, 1, 2, hair);
  if (view.cheer) {
    pen.rect(x - 3, y - 12, 1, 5, coat);
    pen.rect(x + 3, y - 12, 1, 5, lit(coat, 205));
    pen.put(x - 3, y - 13, skin);
    pen.put(x + 3, y - 13, skin);
  } else {
    pen.rect(x - 3, y - 7, 1, 4, lit(coat, 205));
    pen.rect(x + 3, y - 7, 1, 4, lit(coat, 154));
  }
}

}  // namespace fighters
}  // namespace megazillo
