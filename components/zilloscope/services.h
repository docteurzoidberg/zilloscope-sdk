#pragma once
// The device's Home Assistant actions (ESPHome API services). Single source: the ESPHome binding registers them,
// the simulator announces them, with the same names and arguments.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace zilloscope {

enum class ArgType : uint8_t { BOOL, INT, FLOAT, STRING };

struct ServiceArg {
  const char *name;
  ArgType type;
};

struct ServiceInfo {
  const char *name;
  std::vector<ServiceArg> args;
};

// Argument values by name, as text (the binding and the simulator convert from their own types).
using ServiceArgs = std::map<std::string, std::string>;

const std::vector<ServiceInfo> &services();

}  // namespace zilloscope
