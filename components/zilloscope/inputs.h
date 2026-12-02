#pragma once
// Home Assistant values read by the screens, by key (e.g. "weather.condition"). The binding fills them from its
// Home Assistant subscriptions, the simulator from the API or its page.
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>

namespace zilloscope {

class Inputs {
 public:
  void set(const std::string &key, const std::string &value) { values_[key] = value; }
  // The value, if usable (neither missing, empty, "unavailable" nor "unknown"); else nullptr.
  const std::string *usable(const std::string &key) const {
    auto it = values_.find(key);
    if (it == values_.end() || it->second.empty() || it->second == "unavailable" || it->second == "unknown")
      return nullptr;
    return &it->second;
  }
  bool has(const std::string &key) const { return usable(key) != nullptr; }
  std::string text(const std::string &key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  float number(const std::string &key) const {
    const std::string *value = usable(key);
    if (value == nullptr)
      return NAN;
    char *end = nullptr;
    const float result = std::strtof(value->c_str(), &end);
    return end == value->c_str() ? NAN : result;
  }

 private:
  std::map<std::string, std::string> values_;
};

}  // namespace zilloscope
