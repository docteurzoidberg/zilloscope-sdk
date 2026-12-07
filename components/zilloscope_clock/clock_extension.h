#pragma once
// The clock capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the binding
// to hardware is clock_esphome.h. Its setup assistant (clock_setup.h) checks the clock chip and writes the time into
// it; the binding (or the simulator) serves its requests.
#include "../zilloscope/extension.h"
#include "clock_setup.h"

namespace zilloscope {

class Registry;

class ClockExtension : public Extension {
 public:
  ClockExtension() : Extension("clock") {}
  SetupProcedure *setup() override { return &procedure_; }
  ClockProcedure &procedure() { return procedure_; }

 private:
  ClockProcedure procedure_;
};

// Registers the extension's implementation under its name, "clock". On the device, the binding calls it (a capability
// enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void clock_extension_register(Registry &registry);

}  // namespace zilloscope
