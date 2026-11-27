#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {

// Moonlit winter village, twinkling stars, three depths of snowflakes pushed by a slow wind, and Santa's sleigh
// crossing the sky every 9 to 18 s with a trail of sparkles. Ported from the animation lab (SnowAnim). The static
// background (sky, moon, hills, houses) is built once in start() and copied each frame.
class SnowEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "snow"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  void spawn_flake_(int i, zilloscope::Rng &rng, bool anywhere, int w, int h);

  static constexpr int kFlakes = 150, kStars = 36, kTrail = 40;
  std::vector<uint8_t> bg_;
  float fx_[kFlakes]{}, fy_[kFlakes]{}, fv_[kFlakes]{};
  uint8_t fl_[kFlakes]{}, fp_[kFlakes]{};
  uint8_t sx_[kStars]{}, sy_[kStars]{}, sp_[kStars]{};
  float tx_[kTrail]{}, ty_[kTrail]{}, tvx_[kTrail]{}, tvy_[kTrail]{}, tl_[kTrail]{}, tm_[kTrail]{};
  bool active_{false};
  uint32_t next_at_{2500};
  float x_{0}, emit_acc_{0};
  int base_y_{12};
};

// Adds the "snow" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_snow(zilloscope::Registry &registry);

}  // namespace megazillo
