#pragma once
// The Zillominee's notifications, from the mock-up of 2026-11-27: the user kept three of the proposals, as options of
// one screen:
// - style: banner (default; Megazillo's: a band in the type's colour, hazard stripes for an alert, a chip with i, !
//   or !!), icon (a 7 x 7 icon on top: i in a circle, ! in a triangle, a red octagon blinking) or big (the text at
//   twice the size, framed by the type's colour, breathing; blinking for an alert);
// - scroller: the legacy colour line, one row along the bottom edge (default on).
//
// banner and icon: the text in white, still if it fits (4 s, or the notification's timeout), else scrolling through
// once at 20 px/s; big: scrolling through once at 30 px/s. Type 4 is the text alone. Info is cyan, a warning yellow,
// an alert orange.
#include <cstdint>

#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace zillominee {

class NotificationScreen : public zilloscope::NotificationScreen {
 public:
  explicit NotificationScreen(const zilloscope::Params &params);
  bool render(zilloscope::Canvas &canvas, const zilloscope::Notification &notification,
              const zilloscope::ScreenContext &ctx) override;

 private:
  enum class Style : uint8_t { BANNER, ICON, BIG };
  Style style_;
  bool scroller_;
};

// Adds the "zillominee_notification" notification screen type to the registry (called by the generated configuration
// when the YAML uses it).
void register_notification_screen(zilloscope::Registry &registry);

}  // namespace zillominee
