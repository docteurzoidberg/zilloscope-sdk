#include "speaker_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

void speaker_extension_register(Registry &registry) {
  registry.extensions().add("speaker", [](const Params &, Registry &) { return std::make_unique<Extension>("speaker"); });
}

}  // namespace zilloscope
