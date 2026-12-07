#include "sound_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void sound_extension_register(Registry &registry) {
  registry.extensions().add("sound", [](const Params &, Registry &) { return std::make_unique<Extension>("sound"); });
}

}  // namespace zilloscope
