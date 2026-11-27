#pragma once
// Test bench of the simulator page: a definition changed while running (Controller::redefine_effect, set_screen,
// redefine_mode), applied the same way by the simulated device (sim/port) and by the page's mirror (sim/mirror), so
// that the mirror keeps rendering what the device renders.
#include <string>

#include "controller.h"

namespace zilloscope {

// kind: "effect", "screen" (name = the slot, "notification" included) or "mode"; params: "key=value" lines.
inline bool apply_lab(Controller &controller, const std::string &kind, const std::string &name,
                      const std::string &type, const char *params_text) {
  Params params;
  std::string line;
  for (const char *p = params_text;; p++) {
    if (*p == '\n' || *p == 0) {
      const size_t eq = line.find('=');
      if (eq != std::string::npos)
        params[line.substr(0, eq)] = line.substr(eq + 1);
      line.clear();
      if (*p == 0)
        break;
    } else {
      line += *p;
    }
  }
  if (kind == "effect")
    return controller.redefine_effect(name, type, params);
  if (kind == "screen")
    return controller.set_screen(name, type, params);
  if (kind == "mode")
    return controller.redefine_mode(name, type, params);
  return false;
}

}  // namespace zilloscope
