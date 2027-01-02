#pragma once
// What an extension shows instead of the effect, in the effects mode, while it is busy with something the effect would
// slow down or hide (a file received on the memory card: zilloscope_sd/card_transfer.h): a screen of the project. The
// effect is not computed meanwhile, and starts again after it. The extension owns it (Extension::takeover); the controller
// asks it at every step, on the device and in the simulator, and keeps in the display state who has the screen, since when
// and a text only the extension reads: its implementation draws the same on the mirrors, which have it too.
#include <cstddef>
#include <cstdint>
#include <string>

#include "screen.h"

namespace zilloscope {

// The extension's name and its text together, in bytes: what the longest display state leaves (kMaxDisplayState).
constexpr size_t kMaxTakeover = 38;

class ScreenTakeover {
 public:
  virtual ~ScreenTakeover() = default;
  // The screen it needs, in the configuration or not: without it, it never has the screen.
  virtual Slot slot() const = 0;
  // Called once per step, the decision of this step: what it shows, as text (within kMaxTakeover, no ';'); empty:
  // nothing, the effect has the screen. possible: it may have it, or keep it (the effects mode shown, its screen there, no
  // setup assistant); not possible: empty. Each change is a display state sent: not one per step.
  virtual const std::string &step(bool possible) = 0;
  // On the device and its mirrors: what the screen gets, from that text. What ctx points to lives as long as this object,
  // until the next call.
  virtual void fill(const std::string &text, ScreenContext &ctx) = 0;
};

// Who has the screen: no extension, nobody.
struct ShownTakeover {
  std::string extension;
  uint32_t since{0};  // the step it took the screen at
  std::string text;
  bool operator==(const ShownTakeover &o) const {
    return extension == o.extension && since == o.since && text == o.text;
  }
  bool operator!=(const ShownTakeover &o) const { return !(*this == o); }
};

}  // namespace zilloscope
