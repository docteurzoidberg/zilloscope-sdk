#pragma once
// Where they fight: six places. Each has planes painted ahead (fighters_pictures.h, baked by art/generate.mjs) that slide
// at their own pace under a camera, what moves between them, and a ground in perspective, drawn row by row.
#include <cstdint>

#include "../zilloscope_fx/cycles.h"
#include "../zilloscope_fx/fx.h"
#include "../zilloscope_fx/pen.h"
#include "../zilloscope_gfx/canvas.h"

namespace megazillo {
namespace fighters {

using Pen = zilloscope::fx::Pen<192, 64>;

constexpr int kRoam = 128;    // how far the camera goes
constexpr int kGround = 60;   // the row of the feet, which moves with the fighters
constexpr int kEdge = 51;     // the first row of the ground

struct Plane {
  uint16_t w;
  uint8_t top, h;
  uint16_t slide;  // 256ths of the camera's way
  bool full;       // no hole
  const uint32_t *colors;
  const uint8_t *cells;  // 0: nothing there
};

struct View {  // what a place is drawn from
  Pen &pen;
  zilloscope::Canvas &canvas;
  uint64_t now;
  int cam;
  const Plane *planes;  // the place's own, from the farthest
  bool cheer;  // the people who watch lift their arms
};
struct Place {
  const char *name;  // the option's
  void (*draw)(const View &view);
  void (*front)(const View &view);  // nearer than the fighters; none: nullptr
  zilloscope::Rgb shade;            // of the bodies on the ground
};
constexpr int kPlaces = 6;
extern const Place kPlacesInTurn[kPlaces];

void draw_harbour(const View &view);
void front_harbour(const View &view);
void draw_glassworks(const View &view);
void draw_market(const View &view);
void front_market(const View &view);
void draw_greenhouse(const View &view);
void front_greenhouse(const View &view);
void draw_observatory(const View &view);
void front_observatory(const View &view);
void draw_aquarium(const View &view);

// What the places share.
void slide(const View &view, const Plane &plane, int cam);
inline void slide(const View &view, const Plane &plane) { slide(view, plane, view.cam); }
// Someone who watches, 12 pixels tall, by the number that dresses them; light: 256ths.
void onlooker(const View &view, int x, int y, uint32_t who, int light);

inline int grain(int x, int y, int n) {
  return int((zilloscope::fx::hash_xy(uint32_t(x), uint32_t(y)) >> 8) % uint32_t(n));
}
inline zilloscope::Rgb lit(zilloscope::Rgb c, int k) {  // k: 256ths, beyond 256 too
  return zilloscope::Rgb(zilloscope::fx::pen::byte(c.r * k >> 8), zilloscope::fx::pen::byte(c.g * k >> 8),
                         zilloscope::fx::pen::byte(c.b * k >> 8));
}
// An angle that turns by so many steps of the table a second.
inline float angle(uint64_t now, int per_second) {
  return zilloscope::fx::table_phase(now, uint64_t(per_second) * 1000);
}
// How far something has gone at `milli` thousandths of a pixel a second, in a loop of `span` pixels.
inline float gone(uint64_t now, uint32_t milli, uint32_t span) {
  return float(uint32_t(now * milli / 1000 % (uint64_t(span) * 1000))) * 0.001f;
}

// The ground: row(y, deep) gives what colours a row, deep from 0 to 1; that one is called with the place of the world under
// each pixel, always positive (240 is the camera's left end), and with its column.
template<typename Row> void ground(const View &view, const Row &row) {
  for (int y = kEdge; y < Pen::kHeight; y++) {
    const float near = 0.62f + 0.38f * float(y - kEdge) / float(kGround - kEdge);
    const int step = int(65536.0f / near);
    int at = (view.cam + 96 + 240) * 65536 - 96 * step;
    auto color = row(y, float(y - kEdge) / float(Pen::kHeight - kEdge));
    uint8_t *q = view.pen.row(y);
    for (int x = 0; x < Pen::kWidth; x++, at += step, q += 3)
      Pen::write(q, color(at >> 16, x));
  }
}

}  // namespace fighters
}  // namespace megazillo
