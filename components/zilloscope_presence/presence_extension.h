#pragma once
// The presence capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the
// binding to hardware is presence_esphome.h. Its rule (setting "absent_off_ms", the shared YAML's when_absent): the
// display dark after that long without anyone, lit again when someone comes back, unless it was switched off by hand
// meanwhile. Without its sensor, no rule: lit, and the absence counted from its return. Its setup assistant
// (presence_setup.h) checks the sensor and sets the delay, which takes the place of the YAML's.
#include <cstdint>

#include "../zilloscope/extension.h"
#include "../zilloscope/params.h"
#include "presence_setup.h"

namespace zilloscope {

class Registry;

class PresenceExtension : public Extension {
 public:
  explicit PresenceExtension(const Params &params);
  void on_step(const StepContext &context, StepRequests &requests) override;
  void on_display_power(bool on, const StepContext &context) override;
  SetupProcedure *setup() override { return &procedure_; }

 private:
  PresenceProcedure procedure_;  // the delay in use (0: never), the YAML's or the one set
  bool off_{false};
  uint32_t last_seen_step_{0};  // the step someone was last there
};

// Registers the extension's implementation under its name, "presence". On the device, the binding calls it (a
// capability enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void presence_extension_register(Registry &registry);

}  // namespace zilloscope
