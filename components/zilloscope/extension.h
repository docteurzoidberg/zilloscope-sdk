#pragma once
// Extensions (PLAN-EXTENSIONS): what a component brings to the core besides types. An extension is declared once, in
// its component's Python (registry.py, register_extension); its C++ registers its implementation under the same name
// (a <name>_extension_register(Registry &) function, registry.h's extensions()), and the controller creates one for
// each extension the display compiles whose implementation is registered (controller.h, extension()). A capability is
// an extension bound to hardware: on the device, its binding (zilloscope_<capability>, hardware YAML) registers it, so
// a capability enabled but not bound has none, like one that is never present; the simulator and the mirrors register
// those the display enables.
//
// Platform-free, like the rest of the core: a binding to hardware lives in the component's *_esphome.* files.
#include <string>
#include <utility>

namespace zilloscope {

class Extension {
 public:
  explicit Extension(std::string name) : name_(std::move(name)) {}
  virtual ~Extension() = default;
  Extension(const Extension &) = delete;
  Extension &operator=(const Extension &) = delete;

  // The name it is declared by (registry.py), as the YAML and the registry know it.
  const std::string &name() const { return name_; }

 private:
  std::string name_;
};

}  // namespace zilloscope
