#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zilloscope_test {

// Rings going out from the centre, at any size: a function of the time alone. Option: speed.
class RippleEffect : public zilloscope::Effect {
 public:
  static constexpr uint32_t kPeriod = 2000;  // ms: a ring in each

  explicit RippleEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "ripple"; }
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  zilloscope::fx::Pace pace_;
};

// Adds the "ripple" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_ripple(zilloscope::Registry &registry);

}  // namespace zilloscope_test
