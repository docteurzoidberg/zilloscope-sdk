#pragma once
// Mirrors only, during a stream whose frames they cannot get (the relay brings them to the cards): E1.31 STREAM, LIVE ON
// THE DEVICE, a scan line passing down.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class StreamRemoteScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "megazillo_stream_remote" screen type to the registry (called by the generated configuration when the YAML
// uses it).
void register_stream_remote_screen(zilloscope::Registry &registry);

}  // namespace megazillo
