#pragma once
// The Zillominee's look in its screens and views: its palette (kit.h's, as the canvas's colours) and the colour line
// along the bottom edge.
#include <cstdint>

#include "../zilloscope_gfx/canvas.h"
#include "../zillominee_effects/kit.h"

namespace zillominee {
namespace style {

using zilloscope::Rgb;

constexpr Rgb kPalette[] = {Rgb::hex(kit::kPaletteHex[0]), Rgb::hex(kit::kPaletteHex[1]), Rgb::hex(kit::kPaletteHex[2]),
                            Rgb::hex(kit::kPaletteHex[3]), Rgb::hex(kit::kPaletteHex[4]), Rgb::hex(kit::kPaletteHex[5]),
                            Rgb::hex(kit::kPaletteHex[6])};
constexpr int kPaletteSize = kit::kPaletteSize;

// The colour line on row `y`: 5 pixels per colour, moved one pixel every `ms_per_px` ms.
inline void color_line(zilloscope::Canvas &canvas, int y, uint64_t now_ms, uint32_t ms_per_px) {
  const int offset = int(now_ms / ms_per_px % (5 * kPaletteSize));  // reduced first: int would overflow
  for (int x = 0; x < canvas.width(); x++)
    canvas.set(x, y, kPalette[((x + offset) / 5) % kPaletteSize]);
}

}  // namespace style
}  // namespace zillominee
