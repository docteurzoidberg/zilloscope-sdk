#pragma once
// The stream mode without a source: E1.31 STREAM, WAITING FOR SOURCE, a scan line passing down.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class StreamWaitingScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "megazillo_stream_waiting" screen type to the registry (called by the generated configuration when the YAML
// uses it).
void register_stream_waiting_screen(zilloscope::Registry &registry);

}  // namespace megazillo
