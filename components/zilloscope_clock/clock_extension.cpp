#include "clock_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void clock_extension_register(Registry &registry) {
  registry.extensions().add("clock", [](const Params &, Registry &) -> std::unique_ptr<Extension> {
    return std::make_unique<ClockExtension>();
  });
}

}  // namespace zilloscope
