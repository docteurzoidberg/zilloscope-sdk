#pragma once
// What the displays' screens and views share of their look: the colours of their texts, their gauges and their marks, the
// scrolling line of the legacy colours, the page dots. A colour that only one display has stays in its screens (the amber
// of the times and the titles is not the same on both).
#include <cstdint>

#include "../zilloscope_gfx/canvas.h"
#include "palette.h"

namespace zilloscope {
namespace fx {

constexpr Rgb kWhite = Rgb::hex(0xffffff);
constexpr Rgb kKhaki = Rgb::hex(0x9fbf6f);       // the second text of a view, a mark that is lit
constexpr Rgb kDimKhaki = Rgb::hex(0x4a5a32);    // the third one, a mark that is not
constexpr Rgb kRed = Rgb::hex(0xff2a2a);         // a fault, a sound that is off
constexpr Rgb kGreen = Rgb::hex(0x40d860);       // a gauge without a colour of its own, a player that plays
constexpr Rgb kGaugeEmpty = Rgb::hex(0x26301a);  // a gauge's unlit part

// The line of the legacy colours (palette.h) over `width` x `height` pixels from (x, y), `px_per_color` pixels each,
// moving one pixel to the left every `ms_per_px` ms. A part of the width has the colours that the whole line has there.
void color_line(Canvas &canvas, int x, int y, int width, int height, uint64_t now_ms, int px_per_color,
                uint32_t ms_per_px = 40);
// The same over the whole width.
inline void color_line(Canvas &canvas, int y, int height, uint64_t now_ms, int px_per_color, uint32_t ms_per_px = 40) {
  color_line(canvas, 0, y, canvas.width(), height, now_ms, px_per_color, ms_per_px);
}

// The page dots of a view that shows items in turn: 2 x 2, 4 apart, the current one lit; none for a single item. `x` is
// their left edge (Align::LEFT) or their centre (Align::CENTER).
void page_dots(Canvas &canvas, int x, int y, int count, int current, Align align = Align::CENTER);

}  // namespace fx
}  // namespace zilloscope
