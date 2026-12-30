#pragma once
// A bottle of champagne slides in, shakes harder and harder as the pressure rises, then pops: the cork bounces off the
// edges of the display, a jet of foam falls back and rises from the bottom, then goes down. Another bottle every 12 s.
// Variant 4 of the New Year mock-ups, second round (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class CorkEffect : public zilloscope::Effect {
 public:
  explicit CorkEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "cork"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "cork" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_cork(zilloscope::Registry &registry);

}  // namespace zillominee
