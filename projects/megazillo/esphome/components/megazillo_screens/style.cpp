#include "style.h"

namespace megazillo {

using namespace zilloscope;

void draw_color_line(Canvas &canvas, int y, int height, uint64_t now_ms) {
  constexpr int kPixelsPerColor = 8;
  const int offset = int(now_ms / 40 % (kPixelsPerColor * kPaletteSize));  // reduced first: int would overflow
  for (int x = 0; x < canvas.width(); x++) {
    const Rgb color = kPalette[((x + offset) / kPixelsPerColor) % kPaletteSize];
    canvas.vline(x, y, height, color);
  }
}

}  // namespace megazillo
