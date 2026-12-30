#pragma once
// A party: balloons that rise and burst, curled streamers that sway from the ceiling, and two people in pointed hats
// in the lower corners whose party blowers unroll one after the other, then together. Variant 8 of the New Year
// mock-ups, second round (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class PartyEffect : public zilloscope::Effect {
 public:
  explicit PartyEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "party"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "party" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_party(zilloscope::Registry &registry);

}  // namespace zillominee
