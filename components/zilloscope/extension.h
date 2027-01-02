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
// Its settings, from its block of the shared YAML, come as Params when the controller creates it (registry.py,
// register_extension's settings; ControllerConfig::extension_params).
//
// The step's rules: at the start of every step, on the device and in the simulator (a mirror runs none: it reads the
// published state), the controller asks each extension, in its own order (the capabilities', then those added), what
// it wants of the step (on_step, StepRequests), then applies the requests in a fixed order: the brightness limits, the
// darkness, the events, the actions. It keeps the composition: the brightness is the lowest of the limits and of Home
// Assistant's number.
//
// Platform-free, like the rest of the core: a binding to hardware lives in the component's *_esphome.* files.
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "services.h"
#include "setup.h"
#include "types.h"
#include "web_route.h"

namespace zilloscope {

// The core's own extension (registry.py, CORE_EXTENSION): its entities are the zilloscope: block's options, implemented
// by the platform; its services are the controller's (Controller::call), reached through extension_service as every
// extension's.
constexpr const char *kCoreExtension = "core";

// What an extension sees of the display at a step (Controller), or when a notification shows.
struct StepContext {
  uint32_t step{0};
  CapabilityMask present{0};      // the capabilities present at this step
  CapabilityMask was_present{0};  // and at the step before
  Sensed sensed;                  // their values at this step
  WallClock clock;                // the time shown
  bool display_on{true};          // Home Assistant's power switch
  CapabilityMask effect_uses{0};  // the capabilities the effects mode's running effect uses (0: none running)
  // What a setup assistant measures (setup.h): the values as the platform gave them, before the extensions'
  // corrections (Extension::correct), and the platform's peaks since the step before, by key ("motion.jolt": the
  // binding's strongest jolt off the gravity, read faster than the steps); nullptr on a mirror.
  Sensed raw;
  const std::map<std::string, float> *peaks{nullptr};
};

// An action an extension has the controller play at a step.
enum class StepAction : uint8_t { NEXT_EFFECT };

// What the extensions ask of a step, gathered from all of them.
struct StepRequests {
  float brightness_limit{100};  // a percentage of max_brightness: the lowest limit wins
  bool off{false};              // dark, the power switch left on (Controller::rule_off)
  std::vector<std::pair<EventKind, std::string>> events;  // emitted in this order (types.h, Event)
  std::vector<StepAction> actions;                        // played in this order
};

class ScreenTakeover;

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

  // The step's rules (see above): what it asks of this step, added to the requests of the extensions before it.
  virtual void on_step(const StepContext &context, StepRequests &requests) {}
  // Home Assistant switched the display on or off, between two steps (context.step: the last one). Switched on, it
  // also ends the darkness the rules asked for: an extension starts counting again.
  virtual void on_display_power(bool on, const StepContext &context) {}
  // Whether a notification of this type (an index in kNotificationTypeNames) sounds as it shows: the SOUND event,
  // emitted when one extension says so.
  virtual bool sounds(size_t type, const StepContext &context) const { return false; }
  // A setup result that acts on the values the platform gives (motion's rotation): corrects them before the effects
  // see them, each time the platform gives them (Controller::set_sensed), on the device and in the simulator; the
  // mirrors get them corrected.
  virtual void correct(Sensed &sensed) const {}

  // Its setup assistant (setup.h), owned by the extension; nullptr without one.
  virtual SetupProcedure *setup() { return nullptr; }

  // What it shows instead of the effect while it is busy (takeover.h), owned by the extension; nullptr without one. Its
  // implementation draws it on the mirrors too.
  virtual ScreenTakeover *takeover() { return nullptr; }

  // What answers one of the routes it declares (web_route.h), owned by the extension or its binding; nullptr while
  // nothing does. Called on the web server's task.
  virtual WebRoute *web_route(const std::string &name) { return nullptr; }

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
