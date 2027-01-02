#pragma once
// The sd capability's extension (extension.h), declared in this component's __init__.py. Platform-free: the binding
// to hardware is sd_esphome.h. Its setup assistant (sd_setup.h) checks the card, tests it and ejects it; the binding
// (or the simulator) tells it the card and serves its requests.
#include <atomic>

#include "../zilloscope/extension.h"
#include "card_files.h"
#include "card_transfer.h"
#include "sd_setup.h"

namespace zilloscope {

class Registry;

class SdExtension : public Extension {
 public:
  // files: what of the card the display's page shows (card_files.h, card_shown)
  explicit SdExtension(const Params &params) : Extension("sd"), shown_(card_shown(param_text(params, "files"))) {}
  SetupProcedure *setup() override { return &procedure_; }
  SdProcedure &procedure() { return procedure_; }
  CardShown shown() const { return shown_; }
  // The file the card receives: told by the binding or the simulator, shown by the project's transfer screen.
  CardTransfer &transfer() { return transfer_; }
  ScreenTakeover *takeover() override { return &transfer_; }
  // The card's files (card_http.h), once the binding or the simulator can reach them: its route "files".
  void set_files(WebRoute *files) { files_ = files; }
  WebRoute *web_route(const std::string &name) override { return name == "files" ? files_.load() : nullptr; }

 private:
  SdProcedure procedure_;
  CardShown shown_;
  CardTransfer transfer_;
  std::atomic<WebRoute *> files_{nullptr};
};

// Registers the extension's implementation under its name, "sd". On the device, the binding calls it (a capability
// enabled but not bound has none); the simulator and the mirrors, for a display that enables it.
void sd_extension_register(Registry &registry);

}  // namespace zilloscope
