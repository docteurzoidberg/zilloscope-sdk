#pragma once
// The weather mode's view: the animated icon on the left (weather_icons.h), the temperature, the condition and the
// day's low and high on the right, the colour line.
#include "../zilloscope/registry.h"
#include "../zilloscope_mode_weather/weather_mode.h"

namespace megazillo {

class WeatherView : public zilloscope::WeatherView {
 public:
  void render(zilloscope::Canvas &canvas, const zilloscope::WeatherData &weather,
              const zilloscope::ViewContext &ctx) override;
};

// Adds the "megazillo_weather" view type to the registry (called by the generated configuration when the YAML uses it).
void register_weather_view(zilloscope::Registry &registry);

}  // namespace megazillo
