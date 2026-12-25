#pragma once
// The Zillominee's animated weather icons: Megazillo's set (firmware/components/megazillo/weather_icons.cpp),
// redrawn for a 21 x 23 area of the 35 x 25 matrix.
#include <cstdint>
#include <string>

#include "../zilloscope_gfx/canvas.h"

namespace zillominee {

// Draws the icon of a Home Assistant weather condition (sunny, partlycloudy, rainy...) centred on (cx, cy).
void draw_weather_icon(zilloscope::Canvas &canvas, int cx, int cy, const std::string &condition, uint64_t now_ms);

}  // namespace zillominee
