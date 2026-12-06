#include "auto_brightness.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace zilloscope {

namespace {

// A number at `text`, its end in `end`; false if none.
bool number(const char *text, const char **end, float &out) {
  char *stop = nullptr;
  out = std::strtof(text, &stop);
  if (stop == text)
    return false;
  *end = stop;
  return true;
}

float log_lux(float lux) { return std::log10(std::max(0.0f, lux) + 1.0f); }

}  // namespace

bool parse_auto_brightness(const std::string &text, AutoBrightness &out) {
  AutoBrightness parsed;
  const char *at = text.c_str();
  float values[3];
  while (true) {
    float lux, percent;
    if (parsed.count == AutoBrightness::kMaxPoints || !number(at, &at, lux) || *at++ != ':' ||
        !number(at, &at, percent) || lux < 0 || percent < 0 || percent > 100 ||
        (parsed.count > 0 && lux <= parsed.lux[parsed.count - 1]))
      return false;
    parsed.lux[parsed.count] = lux;
    parsed.percent[parsed.count] = percent;
    parsed.count++;
    if (*at == ';')
      break;
    if (*at++ != ',')
      return false;
  }
  for (float &value : values) {
    if (*at++ != ';' || !number(at, &at, value) || value < 0)
      return false;
  }
  if (*at != '\0' || values[1] > 100 || values[2] > 100)
    return false;
  parsed.smoothing_ms = uint32_t(values[0]);
  parsed.hysteresis = values[1];
  parsed.floor = values[2];
  out = parsed;
  return true;
}

float auto_brightness_curve(const AutoBrightness &config, float lux) {
  if (config.count == 0)
    return 100.0f;
  if (lux <= config.lux[0])
    return config.percent[0];
  for (int i = 1; i < config.count; i++) {
    if (lux < config.lux[i]) {
      const float from = log_lux(config.lux[i - 1]), to = log_lux(config.lux[i]);
      const float t = (log_lux(lux) - from) / (to - from);
      return config.percent[i - 1] + t * (config.percent[i] - config.percent[i - 1]);
    }
  }
  return config.percent[config.count - 1];
}

float AutoBrightnessFollower::step(const AutoBrightness &config, float lux, uint32_t dt_ms) {
  lux = std::max(0.0f, lux);
  if (!started_) {  // the first value: taken as it is
    started_ = true;
    smoothed_ = log_lux(lux);
    percent_ = std::max(config.floor, auto_brightness_curve(config, lux));
    return percent_;
  }
  const float weight = config.smoothing_ms == 0 ? 1.0f : float(dt_ms) / float(config.smoothing_ms + dt_ms);
  smoothed_ += (log_lux(lux) - smoothed_) * weight;  // on the curve's scale: a sudden light comes in slowly too
  const float wanted = std::max(config.floor, auto_brightness_curve(config, std::pow(10.0f, smoothed_) - 1.0f));
  // The curve's lowest and highest are reached once within the hysteresis of them: the smoothing only comes near them
  // (a dark room goes down to its brightness, not just near it)
  float low = config.percent[0], high = config.percent[0];
  for (int i = 1; i < config.count; i++) {
    low = std::min(low, config.percent[i]);
    high = std::max(high, config.percent[i]);
  }
  low = std::max(config.floor, low);
  if (std::fabs(wanted - percent_) >= config.hysteresis)
    percent_ = wanted;
  else if (wanted > percent_ && high - wanted < config.hysteresis)
    percent_ = high;
  else if (wanted < percent_ && wanted - low < config.hysteresis)
    percent_ = low;
  return percent_;
}

}  // namespace zilloscope
