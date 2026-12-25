#pragma once
// The tour: an effect that takes several places in turn (worlds, arenas...) has an option that keeps one of them. Its
// value is "tour", the default, or the name of a place; registry.tour() is its schema.
#include <initializer_list>
#include <string>

#include "../zilloscope/params.h"

namespace zilloscope {
namespace fx {

constexpr int kTour = -1;  // every place in turn

// The place that the option names, counted from 0 in `places`; kTour when it names none.
inline int place_of(const Params &params, const char *option, std::initializer_list<const char *> places) {
  const std::string wanted = param_text(params, option, "tour");
  int index = 0;
  for (const char *place : places) {
    if (wanted == place)
      return index;
    index++;
  }
  return kTour;
}

}  // namespace fx
}  // namespace zilloscope
