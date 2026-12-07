#pragma once
// A Home Assistant action (ESPHome API service): its name and typed arguments, as an extension declares it (registry.py,
// registry.Service; the core's: CORE_SERVICES of components/zilloscope/__init__.py). The generated code gives the
// device's binding each one (service_adapter_esphome.h), tools/gen_config.py the simulator.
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

}  // namespace zilloscope
