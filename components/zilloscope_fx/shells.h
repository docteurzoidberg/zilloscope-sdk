#pragma once
// Fireworks for a frame in floats (frame.h), on a small display: a few dozen sparks a shell, placed between the pixels.
// Megazillo's are its own (megazillo_effect_fireworks: thousands of points, written show by show). Everything comes
// from a seed and the time (cycles.h): a shell drawn alone is the one of a show.
#include <cstdint>

#include "frame.h"

namespace zilloscope {
namespace fx {

constexpr uint32_t kShellRiseMs = 850, kShellBurstMs = 1900;

// Where the shells go: from the row `ground`, to open in the columns left to right and the rows top to bottom (all
// included), their sparks `near` to `far` pixels away.
struct ShellSky {
  float ground;
  int left, right, top, bottom;
  int near, far;
};

// The shell `number` of a seed, `at` ms after it left the ground: it rises, then opens in one of five kinds (a peony, a
// ring, two rings, a golden willow, a glitter), in the colours of a party. Returns how much its flash lights the scene,
// 0 to 0.5.
float shell(Frame &frame, const ShellSky &sky, uint32_t seed, uint32_t number, uint32_t at);

// A sky of shells: `slots` launchers, each on a period of its own. Returns the light of their flashes, added up.
float shells(Frame &frame, const ShellSky &sky, uint32_t seed, uint64_t now, int slots);

}  // namespace fx
}  // namespace zilloscope
