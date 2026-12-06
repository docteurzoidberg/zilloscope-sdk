#pragma once
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"

namespace megazillo {

// Glass marbles on green felt: they roll with the display's tilt, knock into each other and bounce off the edges; a
// tap on the frame makes them jump. The motion capability is required, and live: a small simulation stepped at every
// step from the gravity the IMU senses, which the mirrors do not receive (they show a placeholder), so it keeps its
// state from step to step.
class MarblesEffect : public zilloscope::Effect {
 public:
  explicit MarblesEffect(const zilloscope::Params &params);
  const char *type() const override { return "marbles"; }
  zilloscope::EffectCapabilities capabilities() const override;
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void draw_step(zilloscope::Canvas &canvas, const zilloscope::EffectContext &ctx) override;

 private:
  struct Marble {
    float x, y;    // its centre, in pixels
    float vx, vy;  // in pixels per substep
    uint8_t color;
  };
  void knock();  // the knocks between marbles
  void draw(zilloscope::Canvas &canvas) const;

  int count_;  // the count option
  std::vector<Marble> marbles_;
  uint32_t taps_ = 0;         // the tap counter as last seen
  bool taps_known_ = false;  // since the first step
};

// Adds the "marbles" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_marbles(zilloscope::Registry &registry);

}  // namespace megazillo
