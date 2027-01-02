#pragma once
// A file the display receives on its memory card, and its screen (the project's transfer slot, zilloscope/screen.h). The
// binding, or the simulator, tells how far it is (report); in the effects mode, a file long to come takes the screen
// (zilloscope/takeover.h): the effect stops, and starts again once the file is there. An effect and a reception at full
// speed do not fit together on the ESP32.
#include <cstddef>
#include <cstdint>
#include <string>

#include "../zilloscope/takeover.h"

namespace zilloscope {

enum class TransferPhase : uint8_t { RECEIVING, CHECKING, DONE, FAILED };
// The screen's status: "", "CHECKING", "DONE" or "ERROR".
const char *transfer_status(TransferPhase phase);

struct Transfer {
  std::string name;  // the file's, or the pack's
  uint64_t size{0}, done{0};
  TransferPhase phase{TransferPhase::RECEIVING};
};

// What the transfer screen shows.
struct ShownTransfer {
  TransferPhase phase{TransferPhase::RECEIVING};
  uint8_t percent{0};
  uint32_t kilobytes{0};  // the file's size, rounded up; kMaxTransferKilobytes at most
  std::string name;       // transfer_label()
  bool operator==(const ShownTransfer &o) const {
    return phase == o.phase && percent == o.percent && kilobytes == o.kilobytes && name == o.name;
  }
  bool operator!=(const ShownTransfer &o) const { return !(*this == o); }
};
// As the display state carries it: "<phase>:<percent>:<kilobytes>:<name>", the numbers in hexadecimal.
std::string transfer_text(const ShownTransfer &shown);
bool transfer_from_text(const std::string &text, ShownTransfer &shown);

constexpr size_t kMaxTransferLabel = 24;  // bytes
constexpr uint32_t kMaxTransferKilobytes = 0xFFFFFF;  // 16 GB, six digits
// A name fit for the display state: without its separators, cut between two characters, ".." then telling it.
std::string transfer_label(const std::string &name);

class CardTransfer : public ScreenTakeover {
 public:
  static constexpr uint64_t kShownBytes = 300 * 1024;  // ~2 s at the slow speed: less is not worth a cut
  static constexpr uint32_t kResultSteps = 45;         // 1.5 s, long enough to read it
  static constexpr uint32_t kSilence = 150;            // 5 s
  static constexpr uint32_t kTellSteps = 6;            // 0.2 s between two progresses published

  // Told by the platform as the file comes: at its start, as it goes on (at least every second), at its end. With
  // kShownBytes still to come it takes the screen, for as long as it lasts and kResultSteps more. Not heard of for
  // kSilence: failed.
  void report(const Transfer &transfer);
  bool running() const { return known_ && transfer_.phase < TransferPhase::DONE; }
  bool has_screen() const { return !text_.empty(); }
  const ShownTransfer &shown() const { return shown_; }

  Slot slot() const override { return Slot::TRANSFER; }
  const std::string &step(bool possible) override;
  void fill(const std::string &text, ScreenContext &ctx) override;

 private:
  Transfer transfer_;
  bool known_{false}, reported_{false};         // reported: since the last step
  uint32_t since_heard_{0}, since_told_{0};  // in steps
  ShownTransfer shown_;
  std::string text_;      // of shown_, empty while it has not the screen
  ShownTransfer filled_;  // what the screen was given
};

}  // namespace zilloscope
