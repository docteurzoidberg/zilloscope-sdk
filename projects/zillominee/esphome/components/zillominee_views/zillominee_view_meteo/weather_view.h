#pragma once
// The weather mode's view: the animated icon (Megazillo's set, redrawn for the Zillominee) on the left, the temperature
// on the right, over it. Options:
// - speed: pace of the icons' animation, 1 = Megazillo's (default 2);
// - temp_colors: the temperature's colour by steps, "below:#rrggbb;...;:#rrggbb" (ascending, the last one without a
//   threshold for the warmest), the shown (rounded) value compared; default in weather_view.cpp.
#include <string>
#include <vector>

#include "../zilloscope/params.h"
#include "../zilloscope/registry.h"
#include "../zilloscope_fx/fx.h"
#include "../zilloscope_mode_weather/weather_mode.h"

namespace zillominee {

class WeatherView : public zilloscope::WeatherView {
 public:
  explicit WeatherView(const zilloscope::Params &params);
  void render(zilloscope::Canvas &canvas, const zilloscope::WeatherData &weather,
              const zilloscope::ViewContext &ctx) override;

 private:
  struct Step {
    bool open;  // the last step: no threshold
    float below;
    zilloscope::Rgb color;
  };
  static std::vector<Step> parse_steps_(const std::string &text);
  zilloscope::Rgb color_of_(long shown) const;

  zilloscope::fx::Pace pace_;  // the speed option (2: the icons twice as fast as Megazillo's)
  std::vector<Step> steps_;
};

// Adds the "zillominee_meteo" view type to the registry (called by the generated configuration when the YAML uses it).
void register_weather_view(zilloscope::Registry &registry);

}  // namespace zillominee
