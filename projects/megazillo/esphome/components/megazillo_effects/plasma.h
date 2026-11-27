#pragma once
#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace megazillo {

// Classic sine plasma from a 256-entry lookup table. Placeholder until the redesigned effects are ported.
class PlasmaEffect : public zilloscope::Effect {
 public:
  const char *type() const override { return "plasma"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  uint8_t sine_[256];
};

// Adds the "plasma" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_plasma(zilloscope::Registry &registry);

}  // namespace megazillo
