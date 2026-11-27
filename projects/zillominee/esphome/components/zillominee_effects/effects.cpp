#include "effects.h"

#include "aliens.h"
#include "aquarium.h"
#include "fire.h"
#include "sapin.h"
#include "snow.h"

namespace zillominee {

using namespace zilloscope;

void zillominee_effects_register(Registry &registry) {
  registry.effects().add("fire", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new FireEffect(params));
  });
  registry.effects().add("aquarium", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new AquariumEffect(params));
  });
  registry.effects().add("sapin", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new SapinEffect(params));
  });
  registry.effects().add("snow", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new SnowEffect(params));
  });
  registry.effects().add("aliens", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new AliensEffect(params));
  });
}

}  // namespace zillominee
