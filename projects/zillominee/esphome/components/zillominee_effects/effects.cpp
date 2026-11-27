#include "effects.h"

#include "aliens.h"
#include "aquarium.h"
#include "aurora.h"
#include "fire.h"
#include "matrix.h"
#include "plasma.h"
#include "sapin.h"
#include "snow.h"
#include "sunset.h"
#include "warp.h"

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
  registry.effects().add("aurora", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new AuroraEffect(params));
  });
  registry.effects().add("matrix", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new MatrixEffect(params));
  });
  registry.effects().add("plasma", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new PlasmaEffect(params));
  });
  registry.effects().add("warp", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new WarpEffect(params));
  });
  registry.effects().add("sunset", [](const Params &params, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new SunsetEffect(params));
  });
}

}  // namespace zillominee
