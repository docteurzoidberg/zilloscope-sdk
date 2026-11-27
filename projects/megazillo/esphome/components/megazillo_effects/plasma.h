#pragma once
#include "kit.h"

namespace megazillo {

// Classic sine plasma from a 256-entry lookup table. Placeholder until the redesigned effects are ported.
class PlasmaEffect : public Effect {
 public:
  const char *type() const override { return "plasma"; }
  void start(Canvas &canvas, Rng &rng) override;
  void render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) override;

 private:
  uint8_t sine_[256];
};

// Adds the "plasma" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_plasma(Registry &registry);

}  // namespace megazillo
