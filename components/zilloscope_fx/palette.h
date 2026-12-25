#pragma once
// The seven colours of the first Zillominee's multicolour line, which the displays share: their effects and their
// screens.
#include "../zilloscope_gfx/color.h"

namespace zilloscope {
namespace fx {

constexpr int kLegacySize = 7;
constexpr Rgb kLegacy[kLegacySize] = {{0xa2, 0x71, 0xff}, {0xff, 0x61, 0xb2}, {0x61, 0xd3, 0xe3}, {0x71, 0xe3, 0x92},
                                      {0xeb, 0xd3, 0x20}, {0xff, 0x79, 0x30}, {0xa2, 0x30, 0x00}};

}  // namespace fx
}  // namespace zilloscope
