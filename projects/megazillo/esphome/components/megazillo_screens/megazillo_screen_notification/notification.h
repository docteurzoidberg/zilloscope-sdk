#pragma once
// Notifications: a label band (INFO, WARNING, ALERT with hazard stripes; none for "text"), the text in white,
// centred for 4 s (or its timeout) or scrolling once, the colour line.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class NotificationScreen : public zilloscope::NotificationScreen {
 public:
  bool render(zilloscope::Canvas &canvas, const zilloscope::Notification &notification,
              const zilloscope::ScreenContext &ctx) override;
};

// Adds the "megazillo_notification" notification screen type to the registry (called by the generated configuration when the YAML
// uses it).
void register_notification_screen(zilloscope::Registry &registry);

}  // namespace megazillo
