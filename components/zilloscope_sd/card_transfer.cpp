#include "card_transfer.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace zilloscope {

// "sd", then the phase, the percentage, the kilobytes and the name, each with its separator
static_assert(2 + 1 + 1 + 2 + 1 + 6 + 1 + kMaxTransferLabel <= kMaxTakeover, "a transfer fits in the display state");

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

std::string transfer_text(const ShownTransfer &shown) {
  char numbers[24];
  std::snprintf(numbers, sizeof(numbers), "%x:%x:%x:", unsigned(shown.phase), unsigned(shown.percent),
                unsigned(shown.kilobytes));
  return numbers + shown.name;
}

bool transfer_from_text(const std::string &text, ShownTransfer &shown) {
  uint32_t numbers[3];
  const char *at = text.c_str();
  for (uint32_t &number : numbers) {
    char *end = nullptr;
    number = uint32_t(std::strtoul(at, &end, 16));
    if (end == at || *end != ':')
      return false;
    at = end + 1;
  }
  shown.phase = TransferPhase(std::min(numbers[0], uint32_t(TransferPhase::FAILED)));
  shown.percent = uint8_t(std::min(numbers[1], uint32_t(100)));
  shown.kilobytes = numbers[2];
  shown.name = at;
  return true;
}

void CardTransfer::report(const Transfer &transfer) {
  transfer_ = transfer;
  known_ = reported_ = true;
}

const std::string &CardTransfer::step(bool possible) {
  since_heard_ = reported_ ? 0 : since_heard_ + 1;
  since_told_++;
  reported_ = false;
  if (running() && since_heard_ > kSilence) {
    transfer_.phase = TransferPhase::FAILED;  // its sender has gone
    since_heard_ = 0;
  }
  const bool had = has_screen();
  const bool takes = running() && transfer_.phase == TransferPhase::RECEIVING &&
                     transfer_.size >= transfer_.done + kShownBytes;
  const bool keeps = running() || since_heard_ < kResultSteps;
  if (!possible || !(had ? keeps : takes)) {
    text_.clear();
    shown_ = ShownTransfer();
    return text_;
  }
  ShownTransfer next = shown_;
  next.phase = transfer_.phase;
  next.name = transfer_label(transfer_.name);
  const bool failed = next.phase == TransferPhase::FAILED;  // it stays where it was
  if (!failed)
    next.kilobytes = uint32_t(std::min<uint64_t>(kMaxTransferKilobytes, (transfer_.size + 1023) / 1024));
  // The progress from time to time: each change is a display state sent to Home Assistant and to the mirrors
  const bool other = !had || next.phase != shown_.phase || next.name != shown_.name;
  if (!failed && (other || since_told_ >= kTellSteps))
    next.percent = transfer_.size == 0 ? 100 : uint8_t(std::min<uint64_t>(100, transfer_.done * 100 / transfer_.size));
  if (had && next == shown_)
    return text_;
  shown_ = next;
  text_ = transfer_text(shown_);
  since_told_ = 0;
  return text_;
}

void CardTransfer::fill(const std::string &text, ScreenContext &ctx) {
  if (!transfer_from_text(text, filled_))
    return;
  ctx.status = transfer_status(filled_.phase);
  ctx.progress = float(filled_.percent) / 100.0f;
  ctx.name = filled_.name.c_str();
  ctx.kilobytes = filled_.kilobytes;
}

}  // namespace zilloscope
