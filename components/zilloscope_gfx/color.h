#pragma once
#include <cstdint>

namespace zilloscope {

struct Rgb {
  uint8_t r{0}, g{0}, b{0};
  constexpr Rgb() = default;
  constexpr Rgb(uint8_t red, uint8_t green, uint8_t blue) : r(red), g(green), b(blue) {}
  static constexpr Rgb hex(uint32_t value) {
    return Rgb((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
  }
  constexpr bool operator==(const Rgb &other) const { return r == other.r && g == other.g && b == other.b; }
};

// Hue, saturation and value on 0..255.
Rgb hsv(uint8_t hue, uint8_t saturation, uint8_t value);
// Multiplies each channel by factor / 255.
Rgb scale(Rgb color, uint8_t factor);
// Linear mix: amount 0 gives a, 255 gives b.
Rgb mix(Rgb a, Rgb b, uint8_t amount);

}  // namespace zilloscope
