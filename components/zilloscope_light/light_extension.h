#pragma once
// The light capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the binding
// to hardware is light_esphome.h. Its rule: the automatic brightness (auto_brightness.h), a limit of the brightness
// that follows the illuminance while the capability is present, from its setting "curve". Its setup assistant
// (light_setup.h) learns the curve's points; while it runs, the display shows the brightness its slider sets.
#include "../zilloscope/extension.h"
#include "../zilloscope/params.h"
#include "auto_brightness.h"
#include "light_setup.h"

namespace zilloscope {

class Registry;

class LightExtension : public Extension {
 public:
  explicit LightExtension(const Params &params);
  void on_step(const StepContext &context, StepRequests &requests) override;
  SetupProcedure *setup() override { return &procedure_; }

 private:
  LightProcedure procedure_;  // the curve in use: the YAML's, or the learned one (none, count 0: no limit)
  AutoBrightnessFollower follower_;
  uint32_t curve_number_{0};  // the procedure's curve the follower follows
};

// Registers the extension's implementation under its name, "light". On the device, the binding calls it (a capability
// enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void light_extension_register(Registry &registry);

}  // namespace zilloscope
