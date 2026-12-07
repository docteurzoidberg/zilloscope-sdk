#pragma once
// The "setup" feature of the web channel (protocol.h): the page's Setup tab, which leads the extensions' setup
// assistants (components/zilloscope/setup.h) through the controller (controller.h, setup_begin and the others). Added
// by zilloscope_web when a compiled extension declares one (registry.py, register_extension's setup), on the device
// and in the simulator.
//
// Message types, from 48 (JSON as UTF-8 text; a text: length u8, then its bytes):
//   REQUEST    48  client -> device: no payload; answered by one PROCEDURE per procedure, then STATE.
//   PROCEDURE  49  device -> client: JSON {"extension", "title", "version", "results":[keys], "steps":[{"instruction",
//                  "values":[{"key","label","unit"}], "controls":[{"kind": "button" or "slider", "key", "label",
//                  "min", "max", "step"}]}]}: what the page draws (setup.h, SetupInfo).
//   STATE      50  device -> clients: JSON {"extension" (the session's, "" without one), "step", "ready", "live":{key:
//                  value}, "states":{extension: "set 2026-12-07", "from YAML" or "not set"}, "defaults":{extension:
//                  {key: value}} (the result in use, for the line calibration: to copy into the hardware YAML)}. Sent
//                  to every client when it changes (checked once per step by update(): the live values change while
//                  a session runs), and to the client after each of its commands, as their answer.
//   BEGIN      51  client -> device: the extension (text). Refused if it has no procedure, or one runs already.
//   COMMAND    52  client -> device: a control's key (text), then its value (length u16, bytes; a button: "press").
//   NEXT       53  client -> device: no payload; the next step, or after the last one, applies. Refused while the
//                  step's condition is not met.
//   CANCEL     54  client -> device: no payload; ends the session without applying.
//   RESET      55  client -> device: the extension (text); forgets its kept result.
#include <cstdint>
#include <functional>
#include <string>

#include "../zilloscope/controller.h"
#include "protocol.h"

namespace zilloscope {

class SetupFeature {
 public:
  static constexpr uint8_t kRequest = web_protocol::setup::kRequest, kProcedure = web_protocol::setup::kProcedure,
                           kState = web_protocol::setup::kState, kBegin = web_protocol::setup::kBegin,
                           kCommand = web_protocol::setup::kCommand, kNext = web_protocol::setup::kNext,
                           kCancel = web_protocol::setup::kCancel, kReset = web_protocol::setup::kReset;

  // Adds the feature to the channel. The controller may come later (the device makes it after the web server
  // starts): until then the feature's messages are refused.
  bool attach(WebApi &api, std::function<Controller *()> controller);
  // In the platform's loop: sends STATE to every client when it changed: at once when the session, its step, its
  // condition or the states change; when only the live values change, at most every kLiveEvery steps (they change
  // at nearly every step: 30 messages a second to each client filled the device's sending queue, PLAN-CAPABILITIES
  // H24).
  void update();
  static constexpr uint32_t kLiveEvery = 8;  // ~4 a second

  // The JSON payloads (and for the tests): a procedure's description, and the state.
  static std::string procedure(const std::string &extension, const SetupInfo &info);
  std::string state() const;

 private:
  std::string state_(bool live) const;  // live false: the live values left out (what changes at once)
  ErrorCode handle_(const WebRequest &request, const uint8_t *payload, size_t length);

  WebApi *api_{nullptr};
  std::function<Controller *()> controller_;
  std::string last_state_, last_head_;
  uint32_t checked_step_{0}, sent_step_{0};
  bool checked_{false};
};

}  // namespace zilloscope
