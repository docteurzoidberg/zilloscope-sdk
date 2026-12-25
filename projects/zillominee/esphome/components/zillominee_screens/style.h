#pragma once
// The Zillominee's look in its screens and views: its amber, and the core's look (zilloscope_fx/look.h) at its size.
#include <cstdint>

#include "../zilloscope_fx/look.h"

namespace zillominee {
namespace style {

using zilloscope::Rgb;

using zilloscope::fx::kDimKhaki;
using zilloscope::fx::kKhaki;
using zilloscope::fx::kLegacy;
using zilloscope::fx::kLegacySize;
using zilloscope::fx::kWhite;

constexpr Rgb kAmber = Rgb::hex(0xffb030);

// The colour line on row `y`.
inline void color_line(zilloscope::Canvas &canvas, int y, uint64_t now_ms, uint32_t ms_per_px) {
  zilloscope::fx::color_line(canvas, y, 1, now_ms, 5, ms_per_px);
}

}  // namespace style
}  // namespace zillominee
