#include "mic_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void mic_extension_register(Registry &registry) {
  registry.extensions().add("mic", [](const Params &, Registry &) -> std::unique_ptr<Extension> {
    return std::make_unique<MicExtension>();
  });
}

}  // namespace zilloscope
