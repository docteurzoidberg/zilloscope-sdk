#pragma once
// Options of a mode, an effect, a view or a screen, as text, the way the YAML gives them. The ESPHome binding and
// the configuration generated for the simulator and the mirrors pass the same text, so every platform reads it the
// same way.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>

namespace zilloscope {

using Params = std::map<std::string, std::string>;

inline std::string param_text(const Params &params, const char *key, const char *fallback = "") {
  auto it = params.find(key);
  return it == params.end() ? std::string(fallback) : it->second;
}

inline long param_int(const Params &params, const char *key, long fallback) {
  auto it = params.find(key);
  if (it == params.end() || it->second.empty())
    return fallback;
  char *end = nullptr;
  const long value = std::strtol(it->second.c_str(), &end, 0);
  return *end == '\0' ? value : fallback;
}

inline float param_float(const Params &params, const char *key, float fallback) {
  auto it = params.find(key);
  if (it == params.end() || it->second.empty())
    return fallback;
  char *end = nullptr;
  const float value = std::strtof(it->second.c_str(), &end);
  return *end == '\0' ? value : fallback;
}

// 0xRRGGBB, #RRGGBB or a decimal number.
inline uint32_t param_color(const Params &params, const char *key, uint32_t fallback) {
  auto it = params.find(key);
  if (it == params.end() || it->second.empty())
    return fallback;
  const std::string &text = it->second;
  const char *start = text.c_str();
  int base = 0;
  if (text[0] == '#') {
    start++;
    base = 16;
  }
  char *end = nullptr;
  const unsigned long value = std::strtoul(start, &end, base);
  return *end == '\0' ? uint32_t(value & 0xFFFFFF) : fallback;
}

}  // namespace zilloscope
