#pragma once
// Extensions (PLAN-EXTENSIONS): what a component brings to the core besides types. An extension is declared once, in
// its component's Python (registry.py, register_extension): its entities (Home Assistant's, by key and platform) and
// its services (name and arguments, services.h). Its C++ registers its implementation under the same name (a
// <name>_extension_register(Registry &) function, registry.h's extensions()), and the controller creates one for each
// extension the display compiles whose implementation is registered (controller.h, extension()).
//
// A capability is an extension bound to hardware: on the device, its binding (zilloscope_<capability>, hardware YAML)
// registers it, so a capability enabled but not bound has none, like one that is never present; the simulator and
// the mirrors register those the display enables. An extension without hardware is compiled when its component's
// block is in the shared YAML.
//
// The platform makes the entities (the ESPHome binding, or the simulator's API) and links them to the extension by
// (extension, key): the extension publishes their states as text, and gets the values Home Assistant sets, as text.
// Platform-free, like the rest of the core: a binding to hardware lives in the component's *_esphome.* files.
#include <functional>
#include <string>
#include <utility>

#include "services.h"

namespace zilloscope {

class Extension {
 public:
  // Publishes a state of one of an extension's entities: (extension, key, value as text). Set by the platform; an
  // entity the YAML does not declare is skipped there.
  using Publisher = std::function<void(const std::string &extension, const std::string &key, const std::string &value)>;

  explicit Extension(std::string name) : name_(std::move(name)) {}
  virtual ~Extension() = default;
  Extension(const Extension &) = delete;
  Extension &operator=(const Extension &) = delete;

  // The name it is declared by (registry.py), as the YAML and the registry know it.
  const std::string &name() const { return name_; }

  // Home Assistant set one of its entities (number, switch, select, text: the value as text; button: "press").
  virtual void on_control(const std::string &key, const std::string &value) {}
  // One of its services was called, with its arguments as text. False: not one of its services.
  virtual bool on_service(const std::string &service, const ServiceArgs &args) { return false; }

  void set_publisher(Publisher publisher) { publisher_ = std::move(publisher); }

 protected:
  // An entity's state as text: binary_sensor and switch "true"/"false", sensor and number a decimal number, the
  // text of the others; an event: the event type fired.
  void publish(const std::string &key, const std::string &value) const {
    if (publisher_)
      publisher_(name_, key, value);
  }

 private:
  std::string name_;
  Publisher publisher_;
};

}  // namespace zilloscope
