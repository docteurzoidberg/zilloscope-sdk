#pragma once
// Mirrors only, when the device streams frames that no relay brings to them (a source sending straight to the device),
// from the mock-up of 2026-11-27 (proposal D, chosen): an antenna, its waves rushing out in turn, LIVE and a red dot
// blinking, the colour line. Stateless: a function of the step's time.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace zillominee {

class StreamRemoteScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "zillominee_stream_remote" screen type to the registry (called by the generated configuration when the
// YAML uses it).
void register_stream_remote_screen(zilloscope::Registry &registry);

}  // namespace zillominee
