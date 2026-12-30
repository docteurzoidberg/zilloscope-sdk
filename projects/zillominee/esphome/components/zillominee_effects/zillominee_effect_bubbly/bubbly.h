#pragma once
// The display is a glass of champagne: a stream fills it, the foam rises and settles, strings of bubbles go up to the
// surface, then it empties. Another glass every 40 s. Variant 4 of the New Year mock-ups, first round (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class BubblyEffect : public zilloscope::Effect {
 public:
  explicit BubblyEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "bubbly"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "bubbly" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_bubbly(zilloscope::Registry &registry);

}  // namespace zillominee
