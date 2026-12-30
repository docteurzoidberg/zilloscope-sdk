#pragma once
// A DJ in a cap and headphones behind two decks, a wall of equaliser behind them, a crowd seen from behind in front.
// Eight beats out of sixteen, the DJ and the crowd put their hands up. The beat and the levels are made up: no
// microphone. Variant 5 of the New Year mock-ups, second round (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class DjEffect : public zilloscope::Effect {
 public:
  explicit DjEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "dj"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "dj" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_dj(zilloscope::Registry &registry);

}  // namespace zillominee
