#pragma once
// Three dancers on a floor of tiles lit on the beat (three patterns in turn), under a small mirror ball and its three
// beams. They dance together for eight beats, then each on their own. Variant 6 of the New Year mock-ups (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class DancefloorEffect : public zilloscope::Effect {
 public:
  explicit DancefloorEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "dancefloor"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "dancefloor" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_dancefloor(zilloscope::Registry &registry);

}  // namespace zillominee
