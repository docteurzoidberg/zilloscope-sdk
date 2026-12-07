#include "clock_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void clock_extension_register(Registry &registry) {
  registry.extensions().add("clock", [](const Params &, Registry &) { return std::make_unique<Extension>("clock"); });
}

}  // namespace zilloscope
