#include "presence_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void presence_extension_register(Registry &registry) {
  registry.extensions().add("presence", [](const Params &, Registry &) { return std::make_unique<Extension>("presence"); });
}

}  // namespace zilloscope
