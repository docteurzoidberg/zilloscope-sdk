#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {

// 3D starfield seen through a HUD; every 14 s a hyperspace jump stretches the stars into streaks and tints the view
// blue, with a live warp factor readout. Ported from the animation lab (WarpAnim). Per star: 2 divisions for head and
// tail projection plus a Bresenham line, additive.
class WarpEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "warp"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  void spawn_(int i, zilloscope::Rng &rng, float z);

  static constexpr int kStars = 220;
  float x_[kStars]{}, y_[kStars]{}, z_[kStars]{};
  uint8_t t_[kStars]{};
};

// Adds the "warp" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_warp(zilloscope::Registry &registry);

}  // namespace megazillo
