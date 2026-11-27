#pragma once
// The Zillominee's OTA and stream screens, from the mock-up of 2026-11-27:
// - OTA (proposal A, chosen without the colour line and without options): OTA on top, a progress bar with a shine
//   running along its fill, the percentage under it; OK in green once done, red on an error;
// - stream waiting (proposal E, chosen): a test card of the legacy colours, dim, a scan line passing down, E1.31 in a
//   chip;
// - stream remote (proposal D, chosen; mirrors only, when the device streams frames that no relay brings to them, a
//   source sending straight to the device): an antenna, its waves rushing out in turn, LIVE and a red dot blinking.
// Stateless: functions of the step's time and, for the OTA, of the progress and status the controller gives.
#include "../zilloscope/screen.h"

namespace zillominee {

class OtaScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

class StreamWaitingScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

class StreamRemoteScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

}  // namespace zillominee
