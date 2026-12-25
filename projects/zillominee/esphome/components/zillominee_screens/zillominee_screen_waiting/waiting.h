#pragma once
// The Zillominee's waiting screen, after the splash while the Wi-Fi or Home Assistant is not ready (no time yet):
// proposal C of the mock-up of 2026-11-27, from Megazillo's boot screen (boot_screen.cpp), chosen by the user. A small
// radar on the top left (sweep in 3 s, phosphor fading, blips moving from one turn to the next), the signal meter and
// a light on the right (red blinking: starting; amber: waiting for the time), Megazillo's patrolling alien, the comet
// bouncing on the legacy colours and the colour line.
//
// Stateless: each frame is a function of the time since the screen started (the phosphor is the angle behind the
// sweep, the blips are hashes of the turn), so a mirror joining late draws the same frames.
#include <cstdint>
#include <vector>

#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace zillominee {

class WaitingScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;

 private:
  std::vector<float> light_;  // the frame being drawn, RGB as floats (rounded once)
};

// Adds the "zillominee_waiting" screen type to the registry (called by the generated configuration when the YAML uses
// it).
void register_waiting_screen(zilloscope::Registry &registry);

}  // namespace zillominee
