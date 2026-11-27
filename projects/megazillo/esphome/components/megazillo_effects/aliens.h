#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {

// Original creatures on a purple planet under a ringed giant: hopping Blorbs (squash and stretch, blink, one gold),
// walking Kriks, drifting Zibs, pulsing spore plants, and every 10-18 s a saucer with chasing lights sweeping the
// ground with its tractor beam. Ported from the animation lab (AliensAnim). Static background built once in start().
class AliensEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "aliens"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  static constexpr int kStars = 50;
  std::vector<uint8_t> bg_, gy_;
  std::vector<uint8_t> saucer_pal_;  // the saucer's palette, lights rewritten each frame
  uint8_t stars_[kStars * 3]{};
  float bx_[3]{}, bph_[3]{}, bs_[3]{}, blink_[3]{};
  int8_t bd_[3]{};
  float kx_[2]{}, kt_[2]{};
  int8_t kd_[2]{};
  uint8_t kwalk_[2]{};
  float zx_[2]{}, zy_[2]{};
  uint8_t zp_[2]{};
  int8_t zd_[2]{};
  bool ufo_on_{false};
  uint32_t ufo_next_{4000};
  float ufo_x_{0};
  int ufo_dir_{1};
};

// Adds the "aliens" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_aliens(zilloscope::Registry &registry);

}  // namespace megazillo
