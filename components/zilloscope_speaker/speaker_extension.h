#pragma once
// The speaker capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the
// binding to hardware is speaker_esphome.h. Its rule: a notification sounds (the SOUND event, played by the binding)
// while the capability is present, if its type is among the setting "notifications" (bit n for
// kNotificationTypeNames[n]), outside the quiet hours ("quiet_from_min" to "quiet_to_min", minutes of the local day;
// equal or absent: none; from > to: across midnight).
#include <cstdint>

#include "../zilloscope/extension.h"
#include "../zilloscope/params.h"

namespace zilloscope {

class Registry;

class SpeakerExtension : public Extension {
 public:
  explicit SpeakerExtension(const Params &params);
  bool sounds(size_t type, const StepContext &context) const override;
  // Within the quiet hours at that time: no sound then.
  bool quiet_hours(const WallClock &clock) const;

 private:
  uint32_t notifications_{0};
  int quiet_from_min_{-1};
  int quiet_to_min_{-1};
};

// Registers the extension's implementation under its name, "speaker". On the device, the binding calls it (a
// capability enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void speaker_extension_register(Registry &registry);

}  // namespace zilloscope
