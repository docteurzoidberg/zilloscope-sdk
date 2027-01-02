#pragma once
// A file the display receives on its memory card, as its screens know it (the transfer slot, screen.h). The platform
// tells the controller how far it is (Controller::card_transfer); in the effects mode, a file long to come takes the
// screen: the effect stops, nothing of it is computed, and it starts again once the file is there. What is shown is in
// the display state (display_state.h): the mirrors draw the same.
#include <cstddef>
#include <cstdint>
#include <string>

namespace zilloscope {

enum class TransferPhase : uint8_t { RECEIVING, CHECKING, DONE, FAILED };
// The screen's status: "", "CHECKING", "DONE" or "ERROR".
const char *transfer_status(TransferPhase phase);

struct Transfer {
  std::string name;  // the file's, or the pack's
  uint64_t size{0}, done{0};
  TransferPhase phase{TransferPhase::RECEIVING};
};

// What the transfer screen shows; not shown: everything else at its default.
struct ShownTransfer {
  bool shown{false};
  uint32_t since{0};  // the step it took the screen at
  TransferPhase phase{TransferPhase::RECEIVING};
  uint8_t percent{0};
  uint32_t kilobytes{0};  // the file's size, rounded up
  std::string name;       // transfer_label()
  bool operator==(const ShownTransfer &o) const {
    return shown == o.shown && since == o.since && phase == o.phase && percent == o.percent &&
           kilobytes == o.kilobytes && name == o.name;
  }
  bool operator!=(const ShownTransfer &o) const { return !(*this == o); }
};

constexpr size_t kMaxTransferLabel = 24;  // bytes
// A name fit for the display state: without its separators, cut between two characters, ".." then telling it.
std::string transfer_label(const std::string &name);

}  // namespace zilloscope
