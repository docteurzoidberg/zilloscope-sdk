#pragma once
// E1.31 source arbitration (ANSI E1.31-2025), with the rules of ESPHome's e131 component (arbitrate_sources,
// esphome/esphome#23329, merged in 573f036c: E131Component::arbitrate_), rewritten here so that the device, the
// simulator and the relay pick the same source as ESPHome does. Per universe:
// - one source: the highest priority wins, and at equal priority the lowest CID (6.2.3, 6.2.3.3);
// - a Stream_Terminated packet drops its source at once, its values ignored (6.2.6);
// - a source silent for 2.5 s is dropped (network data loss, 6.7.1, annex A);
// - once the winner has left, sources below the best one it kept out (the runner-up) are ignored until a source of
//   at least that priority sends, or until the runner-up has been silent for 2.5 s: the handoff goes to the best
//   remaining source, not to whichever packet comes first;
// - a winner pushed aside becomes the runner-up, timed from its last packet, unless the runner-up kept until then
//   is higher (the winner lowered its priority), or equal and heard later; after a handoff the runner-up stays;
// - Preview_Data packets, priorities above 200 and out-of-sequence packets of the winner are ignored (6.2.6,
//   6.2.3, 6.7.2).
// Platform-free: the caller gives the time in milliseconds, from any origin (wrapping around is fine). The memory
// is allocated by configure() only, and does not depend on the number of sources.
#include <cstdint>
#include <vector>

#include "e131.h"

namespace zilloscope {

constexpr uint8_t kE131MaxPriority = 200;
constexpr uint32_t kE131DataLossTimeoutMs = 2500;
constexpr int8_t kE131SequenceWindow = -20;  // a difference in (-20, 0] is out of sequence

// Sequence counters of the shown sources, to measure the link. A sender numbers each
// universe's packets: a jump of n counts n - 1 missing packets, and a packet older than the last one counts as late
// (it was also counted missing when the jump happened). Packets lost on the way: missing - late.
struct E131Counts {
  uint32_t missing{0};
  uint32_t late{0};
};

enum class E131Decision : uint8_t {
  kIgnore,    // not shown
  kApply,     // values of the universe's source
  kTakeOver,  // a new source: its values, and black for the lights it does not send (apply_e131_rgb blank_rest)
};

class E131Arbiter {
 public:
  // The universes decided on: `universe_count` from `first_universe`. Forgets every source.
  void configure(uint16_t first_universe, int universe_count);
  // Forgets every source.
  void reset();
  // What to do with a packet that parse_e131() accepted, received at `now_ms`.
  E131Decision decide(const E131Data &data, uint32_t now_ms);
  // Some universe has a source that has neither terminated nor been silent for the timeout, or a source kept out
  // that still sends and takes over at its next packet (a still frame is resent only every second or so): the
  // stream goes on across a handoff.
  bool live(uint32_t now_ms) const;
  // Forgets the sources silent for the timeout. To call often (each step): a source gone without its end packet
  // would otherwise come back when the millisecond clock wraps around, 49.7 days later.
  void expire(uint32_t now_ms);
  // The CID of a universe's source at `now_ms`, or nullptr.
  const uint8_t *source(uint16_t universe, uint32_t now_ms) const;
  // Since configure(): kept across reset() and across sources.
  const E131Counts &counts() const { return counts_; }

 private:
  struct Universe {
    uint8_t cid[kE131CidSize]{};
    uint32_t last_ms{0};
    uint32_t runner_up_ms{0};
    uint8_t priority{0};
    uint8_t sequence{0};
    uint8_t runner_up_priority{0};
    bool active{false};
    bool has_runner_up{false};
  };
  static bool current_(const Universe &u, uint32_t now_ms) {
    return u.active && now_ms - u.last_ms < kE131DataLossTimeoutMs;
  }
  static bool runner_up_current_(const Universe &u, uint32_t now_ms) {
    return u.has_runner_up && now_ms - u.runner_up_ms < kE131DataLossTimeoutMs;
  }
  // Index of a universe in universes_, or -1.
  int index_(uint16_t universe) const;

  uint16_t first_universe_{1};
  std::vector<Universe> universes_;
  E131Counts counts_;
};

}  // namespace zilloscope
