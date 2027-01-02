#pragma once
// The transfer screen: a file received on the memory card (zilloscope_sd/card_transfer.h). A card that fills with the progress,
// bytes falling into it; beside it RECEIVING, CHECKING, then READY or FAILED, the file's name, a bar, its percentage and
// its size.
#include "../zilloscope/registry.h"
#include "../zilloscope/screen.h"

namespace megazillo {

class TransferScreen : public zilloscope::Screen {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::ScreenContext &ctx) override;
};

// Adds the "megazillo_transfer" screen type to the registry (called by the generated configuration when the YAML uses
// it).
void register_transfer_screen(zilloscope::Registry &registry);

}  // namespace megazillo
