#pragma once
// The OTA screen (with the progress the core gives) and the stream mode's placeholders: waiting for a source, or live
// on the device for a mirror that cannot get the frames (the relay brings them to the cards).
#include "../zilloscope/screen.h"

namespace megazillo {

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

}  // namespace megazillo
