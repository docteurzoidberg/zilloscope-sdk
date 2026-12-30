#pragma once
// Fireworks (the core's shells, ../zilloscope_fx/shells.h) over a small town, whose roofs light up at each burst and whose
// windows go on and off. Four launchers, seven in the finale, the last seven seconds of every 24. Variant 2 of the New
// Year mock-ups, first round (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class FireworksEffect : public zilloscope::Effect {
 public:
  explicit FireworksEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "fireworks"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  std::vector<uint8_t> roofs_;  // the top row of the town, column by column
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "fireworks" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_fireworks(zilloscope::Registry &registry);

}  // namespace zillominee
