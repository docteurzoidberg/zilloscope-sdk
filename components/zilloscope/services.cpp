#include "services.h"

namespace zilloscope {

const std::vector<ServiceInfo> &services() {
  // Same names and arguments as the Zillominee services, so existing automations carry over.
  static const std::vector<ServiceInfo> table = {
      {"mode", {{"name", ArgType::STRING}}},
      {"mode_next", {}},
      {"mode_prev", {}},
      {"start_effect", {{"name", ArgType::STRING}}},
      {"stop_effect", {}},
      {"next_effect", {}},
      {"previous_effect", {}},
      {"notify", {{"type", ArgType::INT}, {"content", ArgType::STRING}}},
      {"notify_timed", {{"type", ArgType::INT}, {"content", ArgType::STRING}, {"timeout", ArgType::INT}}},
      // Hold the stream mode, or leave it and ignore the current stream until it ends (stream mode: controller.h).
      {"start_stream", {}},
      {"stop_stream", {}},
  };
  return table;
}

}  // namespace zilloscope
