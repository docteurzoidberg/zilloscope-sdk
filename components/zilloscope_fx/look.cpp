#include "look.h"

namespace zilloscope {
namespace fx {

void color_line(Canvas &canvas, int x, int y, int width, int height, uint64_t now_ms, int px_per_color,
                uint32_t ms_per_px) {
  const int offset = int(now_ms / ms_per_px % uint32_t(px_per_color * kLegacySize));  // reduced first: int would overflow
  for (int i = x; i < x + width; i++)
    canvas.vline(i, y, height, kLegacy[(i + offset) / px_per_color % kLegacySize]);
}

void page_dots(Canvas &canvas, int x, int y, int count, int current, Align align) {
  if (count < 2)
    return;
  const int left = align == Align::CENTER ? x - (count * 4 - 2) / 2 : x;
  for (int i = 0; i < count; i++)
    canvas.fill_rect(left + i * 4, y, 2, 2, i == current ? kKhaki : kDimKhaki);
}

}  // namespace fx
}  // namespace zilloscope
