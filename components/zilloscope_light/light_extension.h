#pragma once
// The light capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the binding
// to hardware is light_esphome.h. Its rule: the automatic brightness (auto_brightness.h), a limit of the brightness
// that follows the illuminance while the capability is present, from its setting "curve".
#include "../zilloscope/extension.h"
#include "../zilloscope/params.h"
#include "auto_brightness.h"

namespace zilloscope {

class Registry;

class LightExtension : public Extension {
 public:
  explicit LightExtension(const Params &params);
  void on_step(const StepContext &context, StepRequests &requests) override;

 private:
  AutoBrightness curve_;  // none (count 0): no limit
  AutoBrightnessFollower follower_;
};

// Registers the extension's implementation under its name, "light". On the device, the binding calls it (a capability
// enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void light_extension_register(Registry &registry);

}  // namespace zilloscope
