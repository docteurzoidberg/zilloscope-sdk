#pragma once
// The motion capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the
// binding to hardware is motion_esphome.h. Its rule: a tap on the frame (Sensed::taps, a counter: a change is a tap,
// its first value when the capability comes is none) emits a TAP event and, with the setting "on_tap" next_effect,
// plays the next effect, unless the running effect uses the motion capability (it takes the taps itself).
//
// Its setup assistant (motion_setup.h): the rotation it applies to the acceleration (correct), and the tap threshold
// the binding uses.
#include <cstdint>

#include "../zilloscope/extension.h"
#include "../zilloscope/params.h"
#include "motion_setup.h"

namespace zilloscope {

class Registry;

class MotionExtension : public Extension {
 public:
  explicit MotionExtension(const Params &params);
  void on_step(const StepContext &context, StepRequests &requests) override;
  SetupProcedure *setup() override { return &procedure_; }
  void correct(Sensed &sensed) const override;
  // The tap threshold the assistant set, in g; NaN without one (the binding keeps its YAML's)
  float tap_threshold() const { return procedure_.tap_threshold(); }

 private:
  MotionProcedure procedure_;
  bool next_effect_{false};  // on_tap: next_effect
  uint32_t taps_seen_{0};    // the counter as last seen
  bool taps_known_{false};   // since the capability came
};

// Registers the extension's implementation under its name, "motion". On the device, the binding calls it (a
// capability enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void motion_extension_register(Registry &registry);

}  // namespace zilloscope
