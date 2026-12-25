#include "weather_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/look.h"
#include "weather_icons.h"

namespace zillominee {

using namespace zilloscope;

namespace {

// Freezing violet, cold cyan, mild green, warm yellow, hot orange, very hot red.
constexpr const char *kDefaultSteps = "0:#a271ff;10:#61d3e3;20:#71e392;25:#ebd320;30:#ff7930;:#ff3c28";
constexpr Rgb kUnknown = Rgb::hex(0x61d3e3);
constexpr int kIconX = 10, kIconY = 11;
constexpr int kTempX = 28, kTempY = 8;

}  // namespace

WeatherView::WeatherView(const Params &params)
    : pace_(params, "speed", 2.0f), steps_(parse_steps_(param_text(params, "temp_colors", kDefaultSteps))) {
  if (steps_.empty())
    steps_ = parse_steps_(kDefaultSteps);
}

void WeatherView::render(Canvas &canvas, const WeatherData &weather, const ViewContext &ctx) {
  canvas.clear();
  draw_weather_icon(canvas, kIconX, kIconY, weather.condition,
                    pace_.at(ctx.now_ms));
  char text[12];
  Rgb color = kUnknown;
  if (std::isnan(weather.temperature)) {
    std::snprintf(text, sizeof(text), "--");
  } else {
    const long shown = std::lround(weather.temperature);
    std::snprintf(text, sizeof(text), "%ld\xc2\xb0", shown);
    color = color_of_(shown);
  }
  // Centred on kTempX, moved left when too wide (-18°), up to the right edge.
  const int width = text_width(fonts::HUD_5, text);
  const int left = std::min(kTempX - width / 2, canvas.width() - width);
  // In front of the icon, which may cross it (wind, a wide cloud): its lit pixels only, the icon showing between
  // them (a black outline hid the cloud).
  canvas.text(left, kTempY, fonts::HUD_5, text, color, 1, Align::LEFT);
  fx::color_line(canvas, canvas.height() - 1, 1, ctx.now_ms, 5, 80);
}

std::vector<WeatherView::Step> WeatherView::parse_steps_(const std::string &text) {
  std::vector<Step> steps;
  size_t start = 0;
  while (start <= text.size()) {
    const size_t end = std::min(text.find(';', start), text.size());
    const std::string item = text.substr(start, end - start);
    const size_t colon = item.find(':');
    if (colon != std::string::npos) {
      const std::string threshold = item.substr(0, colon), hex = item.substr(colon + 1);
      const uint32_t value = uint32_t(std::strtoul(hex.c_str() + (hex[0] == '#' ? 1 : 0), nullptr, 16));
      steps.push_back({threshold.empty(), threshold.empty() ? 0 : std::strtof(threshold.c_str(), nullptr),
                       Rgb::hex(value & 0xFFFFFF)});
    }
    start = end + 1;
  }
  return steps;
}

Rgb WeatherView::color_of_(long shown) const {
  for (const auto &step : steps_)
    if (step.open || float(shown) < step.below)
      return step.color;
  return steps_.back().color;
}

void register_weather_view(Registry &registry) {
  registry.views<zilloscope::WeatherView>().add<WeatherView>("zillominee_meteo");
}

}  // namespace zillominee
