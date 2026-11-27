#pragma once
// Megazillo's look, shared by its screens and views: its colours and the scrolling colour line (the Zillominee palette).
#include <cstdint>

#include "../zilloscope_gfx/canvas.h"

namespace megazillo {

constexpr zilloscope::Rgb kPalette[] = {zilloscope::Rgb::hex(0xa271ff), zilloscope::Rgb::hex(0xff61b2),
                                        zilloscope::Rgb::hex(0x61d3e3), zilloscope::Rgb::hex(0x71e392),
                                        zilloscope::Rgb::hex(0xebd320), zilloscope::Rgb::hex(0xff7930),
                                        zilloscope::Rgb::hex(0xa23000)};
constexpr int kPaletteSize = sizeof(kPalette) / sizeof(kPalette[0]);
constexpr zilloscope::Rgb kAmber = zilloscope::Rgb::hex(0xffb000);
constexpr zilloscope::Rgb kKhaki = zilloscope::Rgb::hex(0x9fbf6f);
constexpr zilloscope::Rgb kDimKhaki = zilloscope::Rgb::hex(0x4a5a32);

// The colour line, full width, `height` rows from `y`, scrolling.
void draw_color_line(zilloscope::Canvas &canvas, int y, int height, uint32_t now_ms);

}  // namespace megazillo
