#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"
#include "cycles.h"

namespace megazillo {

// 3D starfield seen through a HUD; every 14 s a hyperspace jump stretches the stars into streaks and tints the view
// blue, with a live warp factor readout. Ported from the animation lab (WarpAnim). Per star: 2 divisions for head and
// tail projection plus a Bresenham line, additive. Each star flies from depth 1 to the depth where it leaves the
// screen, then comes back from depth 1 in another direction (cycles.h): its depth is the distance flown since the
// effect's start, so that a mirror joining late draws the same stars.
class WarpEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "warp"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  static constexpr int kStars = 220;
  uint32_t seed_{0};
  float exit_[kStars]{};    // depth where the star leaves the screen (the same at each of its flights)
  double offset_[kStars]{};  // depth already flown at the start
};

// Adds the "warp" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_warp(zilloscope::Registry &registry);

}  // namespace megazillo
