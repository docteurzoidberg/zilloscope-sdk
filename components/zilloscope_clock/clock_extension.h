#pragma once
// The clock capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the binding
// to hardware is clock_esphome.h. Nothing of its own yet: its rules, settings and sensors come here (PLAN-EXTENSIONS).
namespace zilloscope {

class Registry;

// Registers the extension's implementation under its name, "clock". On the device, the binding calls it (a capability
// enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void clock_extension_register(Registry &registry);

}  // namespace zilloscope
