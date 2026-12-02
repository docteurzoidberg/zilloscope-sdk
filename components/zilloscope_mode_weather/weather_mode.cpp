#include "weather_mode.h"

namespace zilloscope {

WeatherMode::WeatherMode(std::unique_ptr<WeatherView> view, const Params &params)
    : view_(std::move(view)),
      entity_(param_text(params, "entity")),
      low_entity_(param_text(params, "low_entity")),
      high_entity_(param_text(params, "high_entity")) {}

void WeatherMode::render(Canvas &canvas, const ModeContext &ctx) {
  if (keys_name_ != name()) {
    keys_name_ = name();
    keys_[CONDITION] = name() + ".condition";
    keys_[TEMPERATURE] = name() + ".temperature";
    keys_[LOW] = name() + ".low";
    keys_[HIGH] = name() + ".high";
  }
  WeatherData weather;
  if (const std::string *condition = ctx.inputs.usable(keys_[CONDITION]))
    weather.condition = *condition;
  weather.temperature = ctx.inputs.number(keys_[TEMPERATURE]);
  weather.low = ctx.inputs.number(keys_[LOW]);
  weather.high = ctx.inputs.number(keys_[HIGH]);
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
