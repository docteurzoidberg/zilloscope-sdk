#include "sd_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void sd_extension_register(Registry &registry) {
  registry.extensions().add("sd", [](const Params &, Registry &) -> std::unique_ptr<Extension> {
    return std::make_unique<SdExtension>();
  });
}

}  // namespace zilloscope
