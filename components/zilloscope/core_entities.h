#pragma once
// The core's Home Assistant entities (the core's extension, CORE_ENTITIES of components/zilloscope/__init__.py): what
// setting one does, and the text sensor of each state the controller publishes. Platform-free: the ESPHome binding
// and the simulator make the entities (the generic classes, the simulator's API), hand each command here, and publish
// what the controller says; brightness and display power stay the platform's (it keeps them across restarts, and
// applies the panels' brightness), through Hooks.
#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace zilloscope {

class Controller;

class CoreEntities {
 public:
  struct Hooks {
    std::function<void(float percent)> brightness;  // brightness_number: 0..100 % of max_brightness
    std::function<void(bool on)> display;           // display_switch
  };

  CoreEntities(Controller &controller, Hooks hooks) : controller_(controller), hooks_(std::move(hooks)) {}

  // Home Assistant set one of the entities, by its option, with its value as text (extension.h, on_control). False
  // for none of them. A button <service>_button calls the core's service of that name; notification_button sends
  // the notification text with its type, false when there is no text.
  bool control(const std::string &key, const std::string &value);

  // The notification's text and type, as their entities show them (empty, "info" at the start).
  const std::string &notification_text() const { return notification_text_; }
  const char *notification_type() const;

  // The text sensor (its option) of a state the controller publishes (Controller::set_state_listener's key: "mode",
  // "effect", "display", "notification"); nullptr for none.
  static const char *sensor_of(const char *state_key);

 private:
  Controller &controller_;
  Hooks hooks_;
  std::string notification_text_;  // kept as typed, and after it is sent
  size_t notification_type_{0};    // index in kNotificationTypeNames
};

}  // namespace zilloscope
