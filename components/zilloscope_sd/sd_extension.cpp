#include "sd_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void sd_extension_register(Registry &registry) {
  registry.extensions().add("sd", [](const Params &, Registry &) { return std::make_unique<Extension>("sd"); });
}

}  // namespace zilloscope
