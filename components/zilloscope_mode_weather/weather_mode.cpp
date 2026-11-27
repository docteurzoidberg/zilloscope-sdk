#include "weather_mode.h"

namespace zilloscope {

WeatherMode::WeatherMode(std::unique_ptr<WeatherView> view, const Params &params)
    : view_(std::move(view)),
      entity_(param_text(params, "entity")),
      low_entity_(param_text(params, "low_entity")),
      high_entity_(param_text(params, "high_entity")) {}

void WeatherMode::render(Canvas &canvas, const ModeContext &ctx) {
  const std::string &prefix = name();
  WeatherData weather;
  weather.condition = ctx.inputs.has(prefix + ".condition") ? ctx.inputs.text(prefix + ".condition") : std::string();
  weather.temperature = ctx.inputs.number(prefix + ".temperature");
  weather.low = ctx.inputs.number(prefix + ".low");
  weather.high = ctx.inputs.number(prefix + ".high");
  view_->render(canvas, weather, ViewContext{ctx.now_ms, ctx.dt_ms});
}

std::vector<InputSpec> WeatherMode::inputs() const {
  std::vector<InputSpec> specs;
  if (!entity_.empty()) {
    specs.push_back({name() + ".condition", entity_, ""});
    specs.push_back({name() + ".temperature", entity_, "temperature"});
  }
  if (!low_entity_.empty())
    specs.push_back({name() + ".low", low_entity_, ""});
  if (!high_entity_.empty())
    specs.push_back({name() + ".high", high_entity_, ""});
  return specs;
}

void zilloscope_mode_weather_register(Registry &registry) {
  registry.modes().add("weather", [](const Params &params, Registry &registry) -> std::unique_ptr<Mode> {
    std::unique_ptr<WeatherView> view =
        registry.views<WeatherView>().make(param_text(params, "view"), params, registry);
    if (!view)
      return nullptr;
    return std::unique_ptr<Mode>(new WeatherMode(std::move(view), params));
  });
}

}  // namespace zilloscope
