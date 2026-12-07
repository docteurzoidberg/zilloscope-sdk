#include "light_extension.h"

#include <algorithm>
#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

LightExtension::LightExtension(const Params &params) : Extension("light") {
  parse_auto_brightness(param_text(params, "curve"), curve_);
}

void LightExtension::on_step(const StepContext &context, StepRequests &requests) {
  if (curve_.count == 0)
    return;
  if (context.present & capability_bit(Capability::LIGHT))
    follower_.step(curve_, context.sensed.lux, kStepMs);
  else
    follower_.reset();
  requests.brightness_limit = std::min(requests.brightness_limit, follower_.limit());
}

void light_extension_register(Registry &registry) {
  registry.extensions().add("light", [](const Params &params, Registry &) -> std::unique_ptr<Extension> {
    return std::make_unique<LightExtension>(params);
  });
}

}  // namespace zilloscope
