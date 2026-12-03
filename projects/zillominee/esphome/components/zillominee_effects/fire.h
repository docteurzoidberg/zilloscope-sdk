#pragma once
// The fire of the original Zillominee (DisplayFireEffect, "thanks to Liemmerle for the fire effect algorithm"):
// value noise in four octaves scrolling upwards, damped towards the top and the sides, coloured black, red, yellow,
// white. The same frames as the original (tests/zillominee_effects_test.cpp compares them with a verbatim copy), with
// its clock taken from the effect (time since it started, instead of the device's uptime): the start-up ramp plays
// each time the fire starts, and a mirror computes the same frames. One fix: the slow two-hour swing of the flame
// overflowed an int after 36 minutes and jumped; it now swings as intended.
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/registry.h"
#include "../zilloscope/params.h"

namespace zillominee {

class FireEffect : public zilloscope::Effect {
 public:
  explicit FireEffect(const zilloscope::Params &params);
  const char *type() const override { return "fire"; }
  void render(zilloscope::Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  int speed_;  // noise time units per second (the original's speed_, 10)
  std::vector<int> row_attenuation_, column_attenuation_;  // per row and per column, each frame (kept buffers)
};

// Adds the "fire" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_fire(zilloscope::Registry &registry);

}  // namespace zillominee
