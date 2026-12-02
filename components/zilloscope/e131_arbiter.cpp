#include "e131_arbiter.h"

#include <cstring>

namespace zilloscope {

void E131Arbiter::configure(uint16_t first_universe, int universe_count) {
  this->first_universe_ = first_universe;
  this->universes_.assign(universe_count > 0 ? size_t(universe_count) : 0, Universe{});
  this->counts_ = E131Counts{};
}

void E131Arbiter::reset() {
  for (auto &u : this->universes_)
    u = Universe{};
}

int E131Arbiter::index_(uint16_t universe) const {
  if (universe < this->first_universe_ || size_t(universe - this->first_universe_) >= this->universes_.size())
    return -1;
  return universe - this->first_universe_;
}

E131Decision E131Arbiter::decide(const E131Data &data, uint32_t now_ms) {
  if ((data.options & kE131OptionPreviewData) != 0 || data.priority > kE131MaxPriority)
    return E131Decision::kIgnore;
  const int index = this->index_(data.universe);
  if (index < 0)
    return E131Decision::kIgnore;
  Universe *u = &this->universes_[size_t(index)];

  // Network data loss: the source, or the runner-up, has been silent for the timeout.
  if (u->active && !current_(*u, now_ms))
    u->active = false;
  if (u->has_runner_up && !runner_up_current_(*u, now_ms))
    u->has_runner_up = false;

  const bool terminated = (data.options & kE131OptionStreamTerminated) != 0;
  const int by_cid = std::memcmp(data.cid, u->cid, kE131CidSize);

  if (u->active && by_cid == 0) {
    if (terminated) {
      u->active = false;  // the source has stopped: its values are ignored
      return E131Decision::kIgnore;
    }
    const auto diff = int8_t(uint8_t(data.sequence - u->sequence));
    if (diff <= 0 && diff > kE131SequenceWindow) {
      this->counts_.late++;
      return E131Decision::kIgnore;  // out of sequence
    }
    if (diff > 1)
      this->counts_.missing += uint32_t(diff - 1);
    u->priority = data.priority;
    u->sequence = data.sequence;
    u->last_ms = now_ms;
    return E131Decision::kApply;
  }
  if (terminated)
    return E131Decision::kIgnore;  // another source ends its stream

  const bool kept_out = u->active ? data.priority < u->priority || (data.priority == u->priority && by_cid > 0)
                                  : u->has_runner_up && data.priority < u->runner_up_priority;
  if (kept_out) {
    // The best source kept out by the current one is remembered for the handoff.
    if (u->active && (!u->has_runner_up || data.priority >= u->runner_up_priority)) {
      u->runner_up_priority = data.priority;
      u->runner_up_ms = now_ms;
      u->has_runner_up = true;
    }
    return E131Decision::kIgnore;
  }

  // Takeover. A source pushed aside becomes the runner-up, timed from its last packet, unless the runner-up kept
  // until then is higher, or equal and heard later; after a handoff that runner-up stays.
  if (u->active && (!u->has_runner_up || u->runner_up_priority < u->priority ||
                    (u->runner_up_priority == u->priority && now_ms - u->last_ms < now_ms - u->runner_up_ms))) {
    u->has_runner_up = true;
    u->runner_up_priority = u->priority;
    u->runner_up_ms = u->last_ms;
  }
  std::memcpy(u->cid, data.cid, kE131CidSize);
  u->priority = data.priority;
  u->sequence = data.sequence;
  u->last_ms = now_ms;
  u->active = true;
  return E131Decision::kTakeOver;
}

bool E131Arbiter::live(uint32_t now_ms) const {
  for (const auto &u : this->universes_) {
    if (current_(u, now_ms) || runner_up_current_(u, now_ms))
      return true;
  }
  return false;
}

void E131Arbiter::expire(uint32_t now_ms) {
  for (auto &u : this->universes_) {
    if (u.active && !current_(u, now_ms))
      u.active = false;
    if (u.has_runner_up && !runner_up_current_(u, now_ms))
      u.has_runner_up = false;
  }
}

const uint8_t *E131Arbiter::source(uint16_t universe, uint32_t now_ms) const {
  const int index = this->index_(universe);
  if (index < 0)
    return nullptr;
  const Universe &u = this->universes_[size_t(index)];
  return current_(u, now_ms) ? u.cid : nullptr;
}

}  // namespace zilloscope
