#pragma once
// The sound_level capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the binding
// to hardware is sound_level_esphome.h. Nothing of its own yet: its rules, settings and sensors come here (PLAN-EXTENSIONS).
namespace zilloscope {

class Registry;

// Registers the extension's implementation under its name, "sound_level". On the device, the binding calls it (a capability
// enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void sound_level_extension_register(Registry &registry);

}  // namespace zilloscope
