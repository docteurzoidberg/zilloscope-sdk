#pragma once
// Animated weather icons, by Home Assistant condition, centred on (cx, cy).
#include <cstdint>
#include <string>

#include "../zilloscope_gfx/canvas.h"

namespace megazillo {

void draw_weather_icon(zilloscope::Canvas &canvas, int cx, int cy, const std::string &condition, uint32_t now_ms);

}  // namespace megazillo
