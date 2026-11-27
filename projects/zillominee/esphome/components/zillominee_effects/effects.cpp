#include "effects.h"

#include "fire.h"

namespace zillominee {

using namespace zilloscope;

void zillominee_effects_register(Registry &registry) {
  registry.effects().add("fire", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new FireEffect(params));
  });
}

}  // namespace zillominee
