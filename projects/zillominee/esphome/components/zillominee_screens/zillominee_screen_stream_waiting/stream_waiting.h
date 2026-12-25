#pragma once
// The Zillominee's stream mode without a source, from the mock-up of 2026-11-27 (proposal E, chosen): a test card of the
// legacy colours, dim, a scan line passing down, E1.31 in a chip. Stateless: a function of the step's time.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace zillominee {

class StreamWaitingScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "zillominee_stream_waiting" screen type to the registry (called by the generated configuration when the
// YAML uses it).
void register_stream_waiting_screen(zilloscope::Registry &registry);

}  // namespace zillominee
