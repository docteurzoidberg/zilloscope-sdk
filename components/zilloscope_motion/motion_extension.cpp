#include "motion_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

MotionExtension::MotionExtension(const Params &params)
    : Extension("motion"), next_effect_(param_text(params, "on_tap") == "next_effect") {}

void MotionExtension::on_step(const StepContext &context, StepRequests &requests) {
  const CapabilityMask bit = capability_bit(Capability::MOTION);
  if (!(context.present & bit)) {
    taps_known_ = false;
    return;
  }
  if (taps_known_ && context.sensed.taps != taps_seen_) {
    requests.events.emplace_back(EventKind::TAP, "tap");
    if (next_effect_ && !(context.effect_uses & bit))
      requests.actions.push_back(StepAction::NEXT_EFFECT);
  }
  taps_seen_ = context.sensed.taps;
  taps_known_ = true;
}

void motion_extension_register(Registry &registry) {
  registry.extensions().add("motion", [](const Params &params, Registry &) -> std::unique_ptr<Extension> {
    return std::make_unique<MotionExtension>(params);
  });
}

}  // namespace zilloscope
