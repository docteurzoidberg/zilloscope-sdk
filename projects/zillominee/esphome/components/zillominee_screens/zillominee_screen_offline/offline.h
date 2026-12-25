#pragma once
// The Zillominee's offline screen (mirrors only: the device publishes nothing), from the second mock-up of
// 2026-11-27, without any time (the device's is no longer reliable): the user kept three proposals, as options:
// - style: mast (default; Megazillo's radio mast, its waves searching, then a red cross blinking, OFF beside it),
//   unplugged (a plug out of its socket, swaying, a spark snapping, OFF blinking) or no_signal (grey television
//   snow, a dark band rolling down, OFF in a red chip);
// - scroller: the legacy colour line, unlit, with a slow sweep, one row along the bottom edge (default on).
// Stateless: a function of the step's time (the snow is a hash of the step).
#include <cstdint>

#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace zillominee {

class OfflineScreen : public zilloscope::Screen {
 public:
  explicit OfflineScreen(const zilloscope::Params &params);
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;

 private:
  enum class Style : uint8_t { MAST, UNPLUGGED, NO_SIGNAL };
  Style style_;
  bool scroller_;
};

// Adds the "zillominee_offline" screen type to the registry (called by the generated configuration when the YAML uses
// it).
void register_offline_screen(zilloscope::Registry &registry);

}  // namespace zillominee
