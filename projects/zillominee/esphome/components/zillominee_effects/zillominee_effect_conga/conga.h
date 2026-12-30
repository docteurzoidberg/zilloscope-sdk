#pragma once
// A conga line under two garlands: a leader who blows a horn, six more with their hands on the shoulders of the one in
// front, and a dog in a hat. It hops on the beat, kicks every fourth one, and comes back the other way with other
// people. Variant 6 of the New Year mock-ups, second round (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class CongaEffect : public zilloscope::Effect {
 public:
  explicit CongaEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "conga"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "conga" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_conga(zilloscope::Registry &registry);

}  // namespace zillominee
