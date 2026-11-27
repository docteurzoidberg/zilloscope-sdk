#include "core.h"

namespace zilloscope {

void zilloscope_register(Registry &registry) {
  registry.modes().add("effects", [](const Params &, Registry &) -> std::unique_ptr<Mode> {
    return std::unique_ptr<Mode>(new EffectsMode());
  });
}

}  // namespace zilloscope
