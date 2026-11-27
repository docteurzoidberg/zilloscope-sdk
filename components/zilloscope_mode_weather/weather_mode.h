#pragma once
// The "weather" mode: a Home Assistant weather entity, drawn by a view of the project (WeatherView). Options:
// view (the view's type), entity (weather.*: condition from its state, temperature from its attribute), optionally
// low_entity and high_entity (sensors of the day's low and high), then whatever the view reads. Its inputs are
// stored under the mode's name: "<name>.condition", "<name>.temperature", "<name>.low", "<name>.high".
#include <memory>
#include <string>

#include "../zilloscope/mode.h"
#include "../zilloscope/registry.h"

namespace zilloscope {

struct WeatherData {
  std::string condition;  // Home Assistant condition ("sunny", "partlycloudy"...), empty if unknown
  float temperature;      // NAN if unknown, like low and high
  float low;
  float high;
};

class WeatherView {
 public:
  static constexpr const char *kViewKind = "weather";
  virtual ~WeatherView() = default;
  virtual void render(Canvas &canvas, const WeatherData &weather, const ViewContext &ctx) = 0;
};

class WeatherMode : public Mode {
 public:
  WeatherMode(std::unique_ptr<WeatherView> view, const Params &params);
  const char *type() const override { return "weather"; }
  void render(Canvas &canvas, const ModeContext &ctx) override;
  std::vector<InputSpec> inputs() const override;

 private:
  std::unique_ptr<WeatherView> view_;
  std::string entity_, low_entity_, high_entity_;
};

void zilloscope_mode_weather_register(Registry &registry);

}  // namespace zilloscope
