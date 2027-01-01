#pragma once
// Where they fight: planes painted ahead (fighters_places.cpp, baked by art/generate.mjs) that slide at their own pace
// under a camera, what moves between them, and a ground in perspective, drawn row by row.
#include <cstdint>

#include "../zilloscope_fx/pen.h"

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
extern const Plane kHarbourPlanes[5];

// t: seconds of the scene, on its own loop; cheer: the people who watch lift their arms.
void draw_harbour(Pen &pen, zilloscope::Canvas &canvas, uint64_t now_ms, int cam, bool cheer);
void draw_harbour_front(Pen &pen, int cam);

}  // namespace fighters
}  // namespace megazillo
