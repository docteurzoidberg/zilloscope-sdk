#include "presence_extension.h"

#include <memory>

#include "../zilloscope/registry.h"

namespace zilloscope {

PresenceExtension::PresenceExtension(const Params &params)
    : Extension("presence"), absent_off_ms_(uint32_t(param_int(params, "absent_off_ms", 0))) {}

void PresenceExtension::on_step(const StepContext &context, StepRequests &requests) {
  if (absent_off_ms_ == 0)
    return;
  const CapabilityMask bit = capability_bit(Capability::PRESENCE);
  if (!(context.present & bit) || !(context.was_present & bit) || context.sensed.presence) {
    last_seen_step_ = context.step;
    off_ = false;
  } else if (uint64_t(context.step - last_seen_step_) * kStepMs >= absent_off_ms_) {
    off_ = context.display_on;  // switched off by hand: not this rule's darkness (nothing to wake)
  }
  requests.off = requests.off || off_;
}

void PresenceExtension::on_display_power(bool on, const StepContext &context) {
  if (on) {  // switched on by hand while nobody is there: lit, and the absence counted from now
    off_ = false;
    last_seen_step_ = context.step;
  }
}

void presence_extension_register(Registry &registry) {
  registry.extensions().add("presence", [](const Params &params, Registry &) -> std::unique_ptr<Extension> {
    return std::make_unique<PresenceExtension>(params);
  });
}

}  // namespace zilloscope
