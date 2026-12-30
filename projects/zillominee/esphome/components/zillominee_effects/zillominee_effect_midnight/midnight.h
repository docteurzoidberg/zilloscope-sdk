#pragma once
// The New Year in three parts, an effect of the YAML each (variant 1 of the New Year mock-ups, 2026-12-30):
// - countdown: minutes and seconds in gold, a rocket at each whole minute; large digits for the last minute, orange
//   from 10, red from 3, each one bursting into sparks when the next comes. At zero it goes on to the finale by itself:
//   midnight then depends on the display's clock alone, not on the delay of a command.
// - finale: a white flash, then a volley, and the year in gold under fireworks and confetti, every 24 s.
// - celebration: BONNE ANNÉE landing letter by letter, two flutes that clink, the year, every 32 s.
//
// The countdown runs from its start: Home Assistant starts it `countdown` seconds before midnight. The year is the one of
// the nearest New Year, from the display's clock: the same on both sides of midnight.
// Stateless: each frame is a function of the seed drawn at the start, of the time since then and of that year.
#include <cstdint>
#include <string>
#include <vector>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"

namespace zillominee {

class MidnightEffect : public zilloscope::Effect {
 public:
  explicit MidnightEffect(const zilloscope::Params &params);
  const char *type() const override { return "midnight"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void draw_step(zilloscope::Canvas &canvas, const zilloscope::EffectContext &ctx) override;
  void render(zilloscope::Canvas &canvas, uint64_t elapsed_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;
  int year() const { return year_; }  // for the tests

 private:
  enum class Part { COUNTDOWN, FINALE, CELEBRATION };
  static Part part_of(const std::string &name);
  uint32_t countdown_ms_;
  Part part_;
  bool year_given_;  // by the option, not by the clock
  int year_;
  uint32_t seed_{0};
  std::vector<float> light_;  // the frame being drawn, RGB as floats
};

// Adds the "midnight" effect type to the registry (called by the generated configuration when the YAML uses it).
void register_midnight(zilloscope::Registry &registry);

}  // namespace zillominee
