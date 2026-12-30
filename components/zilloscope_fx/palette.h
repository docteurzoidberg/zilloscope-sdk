#pragma once
// The colours that several effects share: the seven of the first Zillominee's multicolour line (the screens of the
// displays use them too), and the six of a party.
#include "../zilloscope_gfx/color.h"
#include "fx.h"

namespace zilloscope {
namespace fx {

constexpr int kLegacySize = 7;
constexpr Rgb kLegacy[kLegacySize] = {{0xa2, 0x71, 0xff}, {0xff, 0x61, 0xb2}, {0x61, 0xd3, 0xe3}, {0x71, 0xe3, 0x92},
                                      {0xeb, 0xd3, 0x20}, {0xff, 0x79, 0x30}, {0xa2, 0x30, 0x00}};

// Confetti, fireworks, spotlights: bright, and told apart from each other on any display.
constexpr int kPartySize = 6;
constexpr Colorf kParty[kPartySize] = {{255, 60, 90},  {255, 170, 30}, {255, 230, 80},
                                       {60, 220, 120}, {50, 170, 255}, {190, 90, 255}};

}  // namespace fx
}  // namespace zilloscope
