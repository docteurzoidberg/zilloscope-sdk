#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {

// Underwater scene: light rays from the surface, seaweed on a sandy floor, bubbles of five sizes rising from three
// vents and popping at the surface. Ported from the animation lab (BubblesAnim). Per frame: ~12.3 k pixel writes and
// ~25 k sine table lookups, no sqrt.
class BubblesEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "bubbles"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  void spawn_(int i, zilloscope::Rng &rng, bool anywhere, int w, int h);

  static constexpr int kBubbles = 44, kPops = 8, kWeeds = 8;
  std::vector<uint8_t> rows_;  // water colour per row
  float bx_[kBubbles]{}, by_[kBubbles]{}, bv_[kBubbles]{}, bw_[kBubbles]{};
  uint8_t br_[kBubbles]{}, bp_[kBubbles]{};
  float pop_x_[kPops]{}, pop_t_[kPops]{};
  uint8_t wx_[kWeeds]{}, wh_[kWeeds]{}, wp_[kWeeds]{};
};

// Adds the "bubbles" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_bubbles(zilloscope::Registry &registry);

}  // namespace megazillo
