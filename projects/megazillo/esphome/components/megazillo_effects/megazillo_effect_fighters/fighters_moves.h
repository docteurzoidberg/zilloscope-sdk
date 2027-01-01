#pragma once
// What the fighters throw, their special moves, their guards, and the burst of a blow. Each is drawn from the time alone.
#include <cstdint>

#include "fighters_places.h"

namespace megazillo {
namespace fighters {

void draw_thrown(Pen &pen, zilloscope::Canvas &canvas, int who, float x, float y, int way, uint64_t now);
// v: seconds since it was let go, below 0 while it is gathered; a, b: the one who does it and the other, on the display.
void draw_special(Pen &pen, zilloscope::Canvas &canvas, int who, float v, float a, float b, int way, uint64_t now);
// open, hit: 0 to 1, how far the guard is up, and how fresh the last blow on it.
void draw_guard(Pen &pen, zilloscope::Canvas &canvas, int who, int x, bool low, int way, float open, float hit, uint64_t now);
// u: 0 to 1, its age.
void draw_burst(Pen &pen, float x, float y, float u, float r, zilloscope::Rgb c, int points);

}  // namespace fighters
}  // namespace megazillo
