#pragma once
// What Megazillo's effects and screens share. They were written in namespace megazillo against Megazillo's own copy of
// the drawing kit, which became the core's (zilloscope_gfx, zilloscope_fx, zilloscope_fonts): the core's names are
// made visible in namespace megazillo, so that the code ports as it was. Also the legacy Zillominee palette.
// Never filtered out of the device's build (registry.source_filter keeps the files no effect names).
#include <cstdint>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"
#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_gfx/rng.h"

namespace megazillo {

using namespace zilloscope;

// Legacy Zillominee palette (multicolour line), shared by the effects and the waiting screen.
constexpr uint8_t kLegacy[7][3] = {{0xa2, 0x71, 0xff}, {0xff, 0x61, 0xb2}, {0x61, 0xd3, 0xe3}, {0x71, 0xe3, 0x92},
                                   {0xeb, 0xd3, 0x20}, {0xff, 0x79, 0x30}, {0xa2, 0x30, 0x00}};

}  // namespace megazillo
