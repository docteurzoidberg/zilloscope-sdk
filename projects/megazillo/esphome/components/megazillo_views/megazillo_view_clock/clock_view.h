#pragma once
// The clock mode's view: hours and minutes in amber, a seconds bar, the date, the colour line.
#include "../zilloscope/registry.h"
#include "../zilloscope_mode_clock/clock_mode.h"

namespace megazillo {

class ClockView : public zilloscope::ClockView {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::WallClock &clock, const zilloscope::ViewContext &ctx) override;
};

// Adds the "megazillo_clock" view type to the registry (called by the generated configuration when the YAML uses it).
void register_clock_view(zilloscope::Registry &registry);

}  // namespace megazillo
