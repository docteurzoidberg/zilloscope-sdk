#pragma once
// The Zillominee's look in its screens and views: its colours and the colour line along the bottom edge.
#include <cstdint>

#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_fx/palette.h"

namespace zillominee {
namespace style {

using zilloscope::Rgb;

using zilloscope::fx::kLegacy;
using zilloscope::fx::kLegacySize;

// The colours its screens and views share (a view's own stay in it).
constexpr Rgb kAmber = Rgb::hex(0xffb030);
constexpr Rgb kKhaki = Rgb::hex(0x9fbf6f);
constexpr Rgb kDimKhaki = Rgb::hex(0x4a5a32);
constexpr Rgb kWhite = Rgb::hex(0xffffff);

// The colour line on row `y`: 5 pixels per colour, moved one pixel every `ms_per_px` ms.
inline void color_line(zilloscope::Canvas &canvas, int y, uint64_t now_ms, uint32_t ms_per_px) {
  const int offset = int(now_ms / ms_per_px % (5 * kLegacySize));  // reduced first: int would overflow
  for (int x = 0; x < canvas.width(); x++)
    canvas.set(x, y, kLegacy[((x + offset) / 5) % kLegacySize]);
}

}  // namespace style
}  // namespace zillominee
