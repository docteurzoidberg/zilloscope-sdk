#pragma once
// The Zillominee's clock view (mode `clock`), from the mock-up of 2026-11-27: the user kept Megazillo's clock
// (proposal A) and the dial (proposal C), as one view with options:
// - style: digital (default; hours:minutes, the seconds bar, the date) or analog (a dial with its hands and the
//   second dot on the left, the digits stacked on the right);
// - hour_color: the hours and the hour hand (default amber); min_color: the minutes and the minute hand (default
//   white); date_color: the date, digital only (default khaki); second_color: the seconds bar (digital) or the second
//   dot (analog) (default red);
// - scroller: the legacy colour line, one row along the bottom edge (default on).
//
// Digits are drawn in cells of a fixed width: the 8-bit-hud font is proportional (its 1 is narrower), so the time
// would otherwise shift as it changes.
#include <cstdint>

#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_mode_clock/clock_mode.h"

namespace zillominee {

class ClockView : public zilloscope::ClockView {
 public:
  explicit ClockView(const zilloscope::Params &params);
  void render(zilloscope::Canvas &canvas, const zilloscope::WallClock &clock,
              const zilloscope::ViewContext &ctx) override;

 private:
  void digital_(zilloscope::Canvas &canvas, const zilloscope::WallClock &clock);
  void analog_(zilloscope::Canvas &canvas, const zilloscope::WallClock &clock);

  bool analog_style_, scroller_;
  zilloscope::Rgb hour_, minute_, date_, second_;
};

// Adds the "zillominee_clock" view type to the registry (called by the generated configuration when the YAML uses it).
void register_clock_view(zilloscope::Registry &registry);

}  // namespace zillominee
