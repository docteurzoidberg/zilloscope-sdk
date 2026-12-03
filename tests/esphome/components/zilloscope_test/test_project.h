#pragma once
// Test project of the core, valid at any size: one screen per slot, a notification screen, a clock view, a weather
// view and two effects. Each draws something that depends on its inputs and its generator (and its name in clear),
// so that a frame tells which screen drew it and whether a mirror follows the device. Used by the native tests
// (tests/test_project.h) and by the test display tests/esphome/devices/testbed.yaml.
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "../zilloscope/controller.h"
#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_mode_clock/clock_mode.h"
#include "../zilloscope_mode_weather/weather_mode.h"

namespace zilloscope_test {

using namespace zilloscope;

// Two centred lines of text, clear of the corners the native tests read.
inline void label(Canvas &canvas, const char *top, const char *bottom) {
  const int y = canvas.height() / 2 - 8;
  canvas.text(canvas.width() / 2, y, fonts::HUD_5, top, Rgb::hex(0xffffff), 1, Align::CENTER);
  if (bottom != nullptr && *bottom)
    canvas.text(canvas.width() / 2, y + 9, fonts::HUD_5, bottom, Rgb::hex(0xc0c0c0), 1, Align::CENTER);
}

// Fills the canvas with `color` (an option), plus a dot at a random place every step.
class TestScreen : public Screen {
 public:
  explicit TestScreen(const Params &params)
      : color_(Rgb::hex(param_color(params, "color", 0x101010))),
        duration_ms_(uint32_t(param_int(params, "duration_ms", 0))),
        label_(param_text(params, "label", "SCREEN")) {}
  void render(Canvas &canvas, const ScreenContext &ctx) override {
    canvas.clear(color_);
    label(canvas, label_.c_str(), ctx.status);
    canvas.set(int(ctx.rng.next() % uint32_t(canvas.width())), int(ctx.rng.next() % uint32_t(canvas.height())),
               Rgb::hex(0xffffff));
  }
  uint32_t duration_ms() const override { return duration_ms_; }

 private:
  Rgb color_;
  uint32_t duration_ms_;
  std::string label_;
};

class TestNotification : public NotificationScreen {
 public:
  bool render(Canvas &canvas, const Notification &notification, const ScreenContext &ctx) override {
    canvas.clear(Rgb::hex(0x0000ff));
    label(canvas, notification.text.c_str(), "");
    canvas.set(0, 0, Rgb(uint8_t(notification.text.size()), uint8_t(notification.type), 0));
    return ctx.elapsed_ms < (notification.timeout_ms ? notification.timeout_ms : 2000);
  }
};

// The time as the first pixel: red = hour, green = minute, blue = second; the step's time as the second: red = its
// bits 24 to 31, green = 32 to 39 (a time that wraps at 2^32 ms shows here).
class TestClockView : public ClockView {
 public:
  void render(Canvas &canvas, const WallClock &clock, const ViewContext &ctx) override {
    canvas.clear(Rgb::hex(0x002000));
    char text[24];
    std::snprintf(text, sizeof(text), "%02d:%02d:%02d", clock.hour, clock.minute, clock.second);
    label(canvas, "CLOCK", clock.valid ? text : "--:--:--");
    canvas.set(0, 0, Rgb(uint8_t(clock.hour), uint8_t(clock.minute), uint8_t(clock.second)));
    canvas.set(1, 0, Rgb(uint8_t(ctx.now_ms >> 24), uint8_t(ctx.now_ms >> 32), 0));
  }
};

// The weather as the first pixel: red = temperature, green = low, blue = high (0 if unknown); second pixel: the
// length of the condition.
class TestWeatherView : public WeatherView {
 public:
  void render(Canvas &canvas, const WeatherData &weather, const ViewContext &ctx) override {
    auto value = [](float v) { return std::isnan(v) ? uint8_t(0) : uint8_t(std::lround(v)); };
    canvas.clear(Rgb::hex(0x200000));
    char text[24];
    std::snprintf(text, sizeof(text), "%d DEG", int(value(weather.temperature)));
    label(canvas, weather.condition.empty() ? "WEATHER" : weather.condition.c_str(), text);
    canvas.set(0, 0, Rgb(value(weather.temperature), value(weather.low), value(weather.high)));
    canvas.set(1, 0, Rgb(uint8_t(weather.condition.size()), 0, 0));
  }
};

// Random dots that stay: the effect's state is its canvas, a late mirror has to replay it.
class SparksEffect : public Effect {
 public:
  const char *type() const override { return "sparks"; }
  void render(Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, Rng &rng) override {
    canvas.set(int(rng.next() % uint32_t(canvas.width())), int(rng.next() % uint32_t(canvas.height())),
               Rgb(uint8_t(rng.next()), uint8_t(rng.next()), uint8_t(rng.next())));
  }
};

class FillEffect : public Effect {
 public:
  explicit FillEffect(const Params &params) : color_(Rgb::hex(param_color(params, "color", 0x404040))) {}
  const char *type() const override { return "fill"; }
  void render(Canvas &canvas, uint64_t now_ms, uint32_t dt_ms, Rng &rng) override { canvas.clear(color_); }

 private:
  Rgb color_;
};

void test_project_register(Registry &registry);

}  // namespace zilloscope_test
