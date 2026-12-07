#pragma once
// What a mirror needs to follow a live effect (EffectCapabilities::live: an effect that draws what the display senses):
// a snapshot of the effect's state, taken by the device at a step, then the values sensed at each step after it. The
// mirror loads the snapshot and runs the same steps with the same values: the same pixels as the device. Bytes in
// little-endian order, floats bit for bit (their exact value: a simulation drifts apart from the smallest error).
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "capabilities.h"

namespace zilloscope {

// Appends values to a byte buffer.
class StateWriter {
 public:
  explicit StateWriter(std::vector<uint8_t> &out) : out_(out) {}
  void u8(uint8_t value) { out_.push_back(value); }
  void u16(uint16_t value) {
    u8(uint8_t(value));
    u8(uint8_t(value >> 8));
  }
  void u32(uint32_t value) {
    u16(uint16_t(value));
    u16(uint16_t(value >> 16));
  }
  void i16(int16_t value) { u16(uint16_t(value)); }
  void f32(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    u32(bits);
  }
  void text(const std::string &value) {  // up to 255 bytes, cut beyond
    const size_t length = value.size() < 255 ? value.size() : 255;
    u8(uint8_t(length));
    out_.insert(out_.end(), value.begin(), value.begin() + long(length));
  }

 private:
  std::vector<uint8_t> &out_;
};

// Reads them back. Past the end, every read gives 0 and ok() turns false: a reader checks ok() once at the end.
class StateReader {
 public:
  StateReader(const uint8_t *data, size_t size) : data_(data), size_(size) {}
  uint8_t u8() {
    if (at_ >= size_) {
      ok_ = false;
      return 0;
    }
    return data_[at_++];
  }
  uint16_t u16() {
    const uint16_t low = u8();
    return uint16_t(low | uint16_t(u8()) << 8);
  }
  uint32_t u32() {
    const uint32_t low = u16();
    return low | uint32_t(u16()) << 16;
  }
  int16_t i16() { return int16_t(u16()); }
  float f32() {
    const uint32_t bits = u32();
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
  }
  std::string text() {
    const size_t length = u8();
    if (at_ + length > size_) {
      ok_ = false;
      at_ = size_;
      return std::string();
    }
    std::string value(reinterpret_cast<const char *>(data_ + at_), length);
    at_ += length;
    return value;
  }
  bool ok() const { return ok_; }
  bool at_end() const { return at_ == size_; }
  size_t remaining() const { return size_ - at_; }

 private:
  const uint8_t *data_;
  size_t size_;
  size_t at_{0};
  bool ok_{true};
};

namespace detail {
// A quantized value (capabilities.h, quantize: a whole number of steps, divided by `steps`) as that whole number:
// read back as float(n) / steps, the very float quantize gave.
inline long whole_steps(float value, float steps, long low, long high) {
  const float n = std::floor(value * steps + 0.5f);
  return n < float(low) ? low : n > float(high) ? high : long(n);
}
}  // namespace detail

// The values of one step, only those of the capabilities in `mask` (the live ones of the running effect), as the
// controller keeps them (quantized), so written as whole numbers of their steps. The mask first.
inline void write_sensed(StateWriter &w, const Sensed &s, CapabilityMask mask) {
  w.u8(uint8_t(mask));
  if (mask & capability_bit(Capability::LIGHT))
    w.u32(uint32_t(detail::whole_steps(s.lux, 1, 0, 2147483647L)));
  if (mask & capability_bit(Capability::PRESENCE))
    w.u8(s.presence ? 1 : 0);
  if (mask & capability_bit(Capability::MOTION)) {
    for (float a : s.acceleration)
      w.i16(int16_t(detail::whole_steps(a, 256, -32768, 32767)));
    w.u32(s.taps);
  }
  if (mask & capability_bit(Capability::MIC)) {
    w.i16(int16_t(detail::whole_steps(s.sound_level, 10, -32768, 32767)));
    w.u8(uint8_t(detail::whole_steps(s.loudness, 255, 0, 255)));
  }
}

// Reads what write_sensed wrote: the values it carries, the others at their default.
inline Sensed read_sensed(StateReader &r, CapabilityMask *mask = nullptr) {
  const CapabilityMask m = r.u8();
  Sensed s;
  if (m & capability_bit(Capability::LIGHT))
    s.lux = float(r.u32());
  if (m & capability_bit(Capability::PRESENCE))
    s.presence = r.u8() != 0;
  if (m & capability_bit(Capability::MOTION)) {
    for (float &a : s.acceleration)
      a = float(r.i16()) / 256;
    s.taps = r.u32();
  }
  if (m & capability_bit(Capability::MIC)) {
    s.sound_level = float(r.i16()) / 10;
    s.loudness = float(r.u8()) / 255;
  }
  if (mask != nullptr)
    *mask = m;
  return s;
}

}  // namespace zilloscope
