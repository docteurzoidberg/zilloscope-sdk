#pragma once
// Megazillo's look, shared by its screens and views: its colours and the scrolling colour line (the Zillominee palette).
#include <cstdint>

#include "../zilloscope_fx/palette.h"
#include "../zilloscope_gfx/canvas.h"

namespace megazillo {

using zilloscope::fx::kLegacy;  // the scrolling line, and the colours of the bars and of the messages
using zilloscope::fx::kLegacySize;

// The colours its views share (a view's own stay in it).
constexpr zilloscope::Rgb kAmber = zilloscope::Rgb::hex(0xffb000);
constexpr zilloscope::Rgb kKhaki = zilloscope::Rgb::hex(0x9fbf6f);
constexpr zilloscope::Rgb kDimKhaki = zilloscope::Rgb::hex(0x4a5a32);
constexpr zilloscope::Rgb kWhite = zilloscope::Rgb::hex(0xffffff);
constexpr zilloscope::Rgb kRed = zilloscope::Rgb::hex(0xff2a2a);
constexpr zilloscope::Rgb kGreen = zilloscope::Rgb::hex(0x40d860);
constexpr zilloscope::Rgb kGaugeEmpty = zilloscope::Rgb::hex(0x26301a);  // a gauge's unlit part

// The page dots of a view that shows items in turn (2 x 2, 4 apart; none for a single item): the current one lit.
// `x`: their left edge (Align::LEFT) or their centre (Align::CENTER).
void draw_page_dots(zilloscope::Canvas &canvas, int x, int y, int count, int current,
                    zilloscope::Align align = zilloscope::Align::CENTER);

// The colour line, full width, `height` rows from `y`, scrolling.
void draw_color_line(zilloscope::Canvas &canvas, int y, int height, uint64_t now_ms);
// The same over the columns x to x + width - 1 only (its colours where the full line has them).
void draw_color_line(zilloscope::Canvas &canvas, int x, int y, int width, int height, uint64_t now_ms);

}  // namespace megazillo
