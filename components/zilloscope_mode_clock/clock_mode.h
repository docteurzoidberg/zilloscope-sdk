#pragma once
// The "clock" mode: the wall clock, drawn by a view of the project (ClockView). Options: view (the view's type),
// then whatever the view reads.
#include <memory>

#include "../zilloscope/mode.h"
#include "../zilloscope/registry.h"

namespace zilloscope {

class ClockView {
 public:
  static constexpr const char *kViewKind = "clock";
  virtual ~ClockView() = default;
  // clock.valid is false until the time is known.
  virtual void render(Canvas &canvas, const WallClock &clock, const ViewContext &ctx) = 0;
};

class ClockMode : public Mode {
 public:
  explicit ClockMode(std::unique_ptr<ClockView> view) : view_(std::move(view)) {}
  const char *type() const override { return "clock"; }
  void render(Canvas &canvas, const ModeContext &ctx) override;

 private:
  std::unique_ptr<ClockView> view_;
};

void zilloscope_mode_clock_register(Registry &registry);

}  // namespace zilloscope
