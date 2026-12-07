#include "sound_level_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void sound_level_extension_register(Registry &registry) {
  registry.extensions().add("sound_level", [](const Params &, Registry &) { return std::make_unique<Extension>("sound_level"); });
}

}  // namespace zilloscope
