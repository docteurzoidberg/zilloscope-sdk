#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {

// Retro synthwave horizon: a striped sun sinking behind two mountain ranges under a violet to orange sky, a magenta
// perspective grid rolling toward the viewer and twinkling stars. Ported from the animation lab (SunsetAnim). Per-row
// depth precomputed, grid columns drawn as short spans per row, sun glow from a table indexed by squared distance.
class SunsetEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "sunset"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  static constexpr int kStars = 40;
  std::vector<uint8_t> hf_, hn_, sky_, body_;
  std::vector<float> zt_, zb_;
  uint8_t stars_[kStars * 3]{};
};

// Adds the "sunset" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_sunset(zilloscope::Registry &registry);

}  // namespace megazillo
