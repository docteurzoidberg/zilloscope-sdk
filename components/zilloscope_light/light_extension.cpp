#include "light_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void light_extension_register(Registry &registry) {
  registry.extensions().add("light", [](const Params &, Registry &) { return std::make_unique<Extension>("light"); });
}

}  // namespace zilloscope
