#pragma once
#include <cstdint>

namespace zilloscope {

// xorshift32: small, fast and reproducible from a seed, the same on the ESP32 and in WebAssembly.
class Rng {
 public:
  explicit Rng(uint32_t seed = 0x6d7a6c6f) : state_(seed ? seed : 1) {}
  void seed(uint32_t seed) { state_ = seed ? seed : 1; }
  // Its whole state (seed() sets it back): a live effect's snapshot carries it (zilloscope/live_state.h).
  uint32_t state() const { return state_; }
  uint32_t next() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return state_;
  }
  // Uniform in [0, bound).
  uint32_t below(uint32_t bound) { return bound ? next() % bound : 0; }
  // Uniform in [low, high].
  // Computed in unsigned: no signed overflow, whatever the bounds (the full range gives below(0), so low).
  int32_t range(int32_t low, int32_t high) {
    return int32_t(uint32_t(low) + below(uint32_t(high) - uint32_t(low) + 1u));
  }

 private:
  uint32_t state_;
};

}  // namespace zilloscope
