#pragma once
// The "home" feature of the web channel (protocol.h): the page's home tab, a dashboard of the display. What it shows
// and what it changes go through this channel only (not ESPHome's entities): the same on every display, with or
// without ESPHome's interface, and in the simulator. Always added by zilloscope_web.
//
// Message types, from 24 (payloads little endian; JSON as UTF-8 text):
//   REQUEST     24  client -> device: no payload; answered by INFO, then STATE.
//   INFO        25  device -> client: JSON {"project", "modes":[{"name","type"}], "effects":[names],
//                   "notification_types":[{"name","value"}] (the
//                   notify service's type), "mirror": bool (the display serves its mirror module)}.
//   STATE       26  device -> clients: JSON {"display" (the encoded display state, controller.h), "text" (the shown
//                   notification), "on", "brightness" (%), "mode", "effect", "inputs":{key: value} (the Home
//                   Assistant values the modes read, for the page's mirror)}. Sent to every client when it changes
//                   (checked once per step by update(), request 0), and to the client after each of its commands, as
//                   their answer (the HTTP fallback's clients get nothing else).
//   CALL        27  client -> device: one of the core's services (Controller::call), as Home Assistant calls it: its name
//                   (length u8, bytes), its argument count u8, then each argument: name (length u8, bytes) and value
//                   as text (length u16, bytes). Refused if unknown or invalid.
//   POWER       28  client -> device: u8, 1 on, 0 off (the display switch).
//   BRIGHTNESS  29  client -> device: u8, a percentage (0 to 100).
#include <cstdint>
#include <functional>
#include <string>

#include "../zilloscope/controller.h"
#include "protocol.h"

namespace zilloscope {

class HomeFeature {
 public:
  static constexpr uint8_t kRequest = web_protocol::home::kRequest, kInfo = web_protocol::home::kInfo,
                           kState = web_protocol::home::kState, kCall = web_protocol::home::kCall,
                           kPower = web_protocol::home::kPower,
                           kBrightness = web_protocol::home::kBrightness;  // protocol.json

  // What the platform does for the page: the display switch, the brightness (the controller's, or a light's on a
  // device whose brightness is its light's), and the brightness shown.
  struct Hooks {
    std::function<void(bool on)> set_power;
    std::function<void(float percent)> set_brightness;
    std::function<float()> brightness;
    std::string project;
    bool mirror{false};
  };

  // Adds the feature to the channel. The controller may come later (the device makes it after the web server
  // starts): until then the feature's messages are refused.
  bool attach(WebApi &api, std::function<Controller *()> controller, Hooks hooks);
  // In the platform's loop: sends STATE to every client when it changed, at most once per step. Builds nothing while
  // no page is connected, nor while the controller's revision, the brightness and the power stay the same.
  void update();

  // The JSON payloads (and for the tests).
  std::string info() const;
  std::string state() const;

 private:
  ErrorCode handle_(const WebRequest &request, const uint8_t *payload, size_t length);
  void send_state_(const WebRequest &request);

  WebApi *api_{nullptr};
  std::function<Controller *()> controller_;
  Hooks hooks_;
  std::string last_state_;
  uint32_t checked_step_{0};
  bool checked_{false};
  // What STATE was last built from: built again only when one of them changes.
  bool built_{false};
  uint32_t built_revision_{0};
  int built_brightness_{0};
  bool built_on_{false};
};

}  // namespace zilloscope
