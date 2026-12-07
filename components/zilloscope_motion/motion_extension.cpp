#include "motion_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void motion_extension_register(Registry &registry) {
  registry.extensions().add("motion", [](const Params &, Registry &) { return std::make_unique<Extension>("motion"); });
}

}  // namespace zilloscope
