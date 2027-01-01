#pragma once
// A fighting game of its own that plays by itself, match after match: two original characters on a quay at sunset.
#include <cstdint>

#include "../zilloscope/effect.h"
#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "fighters_match.h"
#include "fighters_places.h"

namespace megazillo {

class FightersEffect : public zilloscope::Effect {
 public:
  explicit FightersEffect(const zilloscope::Params &params);
  const char *type() const override { return "fighters"; }
  void start(zilloscope::Canvas &canvas, zilloscope::Rng &rng) override;
  void render(zilloscope::Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, zilloscope::Rng &rng) override;

 private:
  void body_(fighters::Pen &pen, int side, const fighters::Seen &seen, int x, int white) const;
  void health_(fighters::Pen &pen, float u) const;
  void words_(fighters::Pen &pen, float t, float u, int winner_x) const;

  bool bars_, combos_;
  uint32_t seed_{1};
  uint32_t number_{UINT32_MAX};  // the match planned
  fighters::Match match_;
};

void register_fighters(zilloscope::Registry &registry);

}  // namespace megazillo
