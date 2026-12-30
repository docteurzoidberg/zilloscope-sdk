#pragma once
// A large mirror ball that turns, its facets of about two LEDs, its spots of light running along the walls, and four
// coloured beams from the ceiling. The colours change every four beats. Variant 5 of the New Year mock-ups
// (2026-12-30).
//
// Stateless: each frame is a function of the seed drawn at the start and of the time since then.
#include <cstdint>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"

namespace zillominee {

class MirrorBallEffect : public zilloscope::Effect {
 public:
  explicit MirrorBallEffect(const zilloscope::Params &params) : pace_(params) {}
  const char *type() const override { return "mirror_ball"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  // A pixel of the ball, computed once: its place, its row of facets, its longitude, its light.
  struct Spot {
    int8_t x, y;
    uint8_t row;
    float longitude;  // 256 a turn
    float facing;     // how much it faces the light, from the upper left
    float depth;      // how much it faces us
  };
  zilloscope::fx::Pace pace_;
  uint32_t seed_{0};
  std::vector<Spot> ball_;
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "mirror_ball" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_mirror_ball(zilloscope::Registry &registry);

}  // namespace zillominee
