#pragma once
// Megazillo's look, shared by its screens and views: its amber, and the core's look (zilloscope_fx/look.h) at its size.
#include <cstdint>

#include "../zilloscope_fx/look.h"

namespace megazillo {

using zilloscope::fx::kDimKhaki;
using zilloscope::fx::kGaugeEmpty;
using zilloscope::fx::kGreen;
using zilloscope::fx::kKhaki;
using zilloscope::fx::kLegacy;
using zilloscope::fx::kLegacySize;
using zilloscope::fx::kRed;
using zilloscope::fx::kWhite;

constexpr zilloscope::Rgb kAmber = zilloscope::Rgb::hex(0xffb000);

inline void draw_page_dots(zilloscope::Canvas &canvas, int x, int y, int count, int current,
                           zilloscope::Align align = zilloscope::Align::CENTER) {
  zilloscope::fx::page_dots(canvas, x, y, count, current, align);
}
inline void draw_color_line(zilloscope::Canvas &canvas, int y, int height, uint64_t now_ms) {
  zilloscope::fx::color_line(canvas, y, height, now_ms, 8);
}
inline void draw_color_line(zilloscope::Canvas &canvas, int x, int y, int width, int height, uint64_t now_ms) {
  zilloscope::fx::color_line(canvas, x, y, width, height, now_ms, 8);
}

}  // namespace megazillo
