// The file received on the memory card, on the screen (transfer.h). Apart from controller.cpp to be read on its own; the
// same class.
#include <algorithm>

#include "controller.h"

namespace zilloscope {

const char *transfer_status(TransferPhase phase) {
  switch (phase) {
    case TransferPhase::CHECKING: return "CHECKING";
    case TransferPhase::DONE: return "DONE";
    case TransferPhase::FAILED: return "ERROR";
    default: return "";
  }
}

std::string transfer_label(const std::string &name) {
  std::string out = name;
  for (char &c : out)
    if (c == ';' || c == ':' || uint8_t(c) < 0x20 || c == 0x7F)
      c = '_';
  if (out.size() <= kMaxTransferLabel)
    return out;
  size_t end = kMaxTransferLabel - 2;
  while (end > 0 && (uint8_t(out[end]) & 0xC0) == 0x80)  // inside a character
    end--;
  return out.substr(0, end) + "..";
}

void Controller::card_transfer(const Transfer &transfer) {
  transfer_ = transfer;
  transfer_heard_ = change_step_();
  transfer_known_ = true;
}

bool Controller::transfer_running() const { return transfer_known_ && transfer_.phase < TransferPhase::DONE; }

bool Controller::transfer_at_full_speed() const {
  return shown_transfer_.shown || (!effects_mode_() && mode_ != kStreamMode);
}

// Decided at this step, before drawing it, and published with the display state.
void Controller::advance_transfer_() {
  if (transfer_running() && step_ - transfer_heard_ > kTransferSilence) {
    transfer_.phase = TransferPhase::FAILED;  // its sender has gone
    transfer_heard_ = step_;
  }
  const bool possible = effects_mode_() && (state_ == State::MAIN || state_ == State::NOTIFY) &&
                        setup_.extension().empty() && screens_[size_t(Slot::TRANSFER)];
  ShownTransfer next = shown_transfer_;
  if (!next.shown) {
    if (!possible || !transfer_known_ || transfer_.phase != TransferPhase::RECEIVING ||
        transfer_.size < transfer_.done + kTransferShownBytes)
      return;
    next.shown = true;
    next.since = step_;
  } else if (!possible || (!transfer_running() && step_ - transfer_heard_ >= kTransferResultSteps)) {
    shown_transfer_ = ShownTransfer();
    changed_();
    if (effect_ && effects_mode_())
      start_effect_at_(effect_index_, step_);
    return;
  }
  next.phase = transfer_.phase;
  next.name = transfer_label(transfer_.name);
  const bool failed = next.phase == TransferPhase::FAILED;  // it stays where it was
  if (!failed)
    next.kilobytes = uint32_t((transfer_.size + 1023) / 1024);
  // The progress from time to time: each change is a display state sent to Home Assistant and to the mirrors
  const bool other = next.phase != shown_transfer_.phase || next.name != shown_transfer_.name || !shown_transfer_.shown;
  if (!failed && (other || step_ - transfer_told_ >= kTransferTellSteps))
    next.percent = transfer_.size == 0 ? 100 : uint8_t(std::min<uint64_t>(100, transfer_.done * 100 / transfer_.size));
  if (next == shown_transfer_)
    return;
  shown_transfer_ = next;
  transfer_told_ = step_;
  changed_();
}

}  // namespace zilloscope
