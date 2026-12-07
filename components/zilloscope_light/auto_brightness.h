#pragma once
// Automatic brightness (the light capability's options, zilloscope: capabilities: light: curve:): the illuminance
// the capability senses (capabilities.h, Sensed::lux) gives a brightness by a curve of points. Home Assistant's
// Brightness number stays the ceiling: the display takes the lower of the two (decision 11 of the plan).
//
// Followed at each step from the step's snapshot, on the device and in the simulator (the mirrors get the brightness
// in the display state): the illuminance smoothed (an exponential average over `smoothing_ms`) and the curve read
// between two points, both on a logarithmic scale of lux (the eye's), then a hysteresis: the brightness moves only
// when the curve asks for `hysteresis` percent more or less than it has, so that a noisy sensor, or one that sees the
// display itself, does not make it waver. Never below `floor` percent (a HUB75 panel loses its shades lower down), unless
// Home Assistant's number is lower.
#include <cstdint>
#include <string>

namespace zilloscope {

struct AutoBrightness {
  static constexpr int kMaxPoints = 8;
  int count{0};  // 0: no automatic brightness
  float lux[kMaxPoints]{};
  float percent[kMaxPoints]{};  // 0..100
  uint32_t smoothing_ms{10000};
  float hysteresis{5};  // percent
  float floor{0};       // percent
};

// From the extension's setting "curve" (__init__.py, curve_setting):
// "lux:percent,lux:percent...;smoothing_ms;hysteresis;floor", the lux strictly increasing. False (and nothing set) for
// an empty or malformed text.
bool parse_auto_brightness(const std::string &text, AutoBrightness &out);

// The brightness the curve asks for at that illuminance, in percent (no smoothing, no hysteresis).
float auto_brightness_curve(const AutoBrightness &config, float lux);

class AutoBrightnessFollower {
 public:
  // At each step: the illuminance of the step, `dt_ms` after the previous one. Returns the limit, in percent.
  float step(const AutoBrightness &config, float lux, uint32_t dt_ms);
  // The light capability gone (or not yet there): no limit until it comes back, then the curve at once.
  void reset() { started_ = false; }
  float limit() const { return started_ ? percent_ : 100.0f; }

 private:
  bool started_{false};
  float smoothed_{0};  // log10(lux + 1)
  float percent_{100};
};

}  // namespace zilloscope
