#pragma once
// A test project for the native tests of the core: one screen per slot, a notification screen, a clock view, a
// weather view and two effects, all valid at any size. Each draws something that depends on its inputs and its
// generator, so that a frame tells which screen drew it and whether a mirror follows the device.
#include <cmath>
#include <memory>

#include "../components/zilloscope/controller.h"
#include "../components/zilloscope/core.h"
#include "../components/zilloscope_mode_clock/clock_mode.h"
#include "../components/zilloscope_mode_weather/weather_mode.h"

namespace zilloscope_test {

using namespace zilloscope;

// Fills the canvas with `color` (an option), plus a dot at a random place every step.
class TestScreen : public Screen {
 public:
  explicit TestScreen(const Params &params)
      : color_(Rgb::hex(param_color(params, "color", 0x101010))),
        duration_ms_(uint32_t(param_int(params, "duration_ms", 0))) {}
  void render(Canvas &canvas, const ScreenContext &ctx) override {
    canvas.clear(color_);
    canvas.set(int(ctx.rng.next() % uint32_t(canvas.width())), int(ctx.rng.next() % uint32_t(canvas.height())),
               Rgb::hex(0xffffff));
  }
  uint32_t duration_ms() const override { return duration_ms_; }

 private:
  Rgb color_;
  uint32_t duration_ms_;
};

class TestNotification : public NotificationScreen {
 public:
  bool render(Canvas &canvas, const Notification &notification, const ScreenContext &ctx) override {
    canvas.clear(Rgb::hex(0x0000ff));
    canvas.set(0, 0, Rgb(uint8_t(notification.text.size()), uint8_t(notification.type), 0));
    return ctx.elapsed_ms < (notification.timeout_ms ? notification.timeout_ms : 2000);
  }
};

// The time as the first pixel: red = hour, green = minute, blue = second.
class TestClockView : public ClockView {
 public:
  void render(Canvas &canvas, const WallClock &clock, const ViewContext &ctx) override {
    canvas.clear(Rgb::hex(0x002000));
    canvas.set(0, 0, Rgb(uint8_t(clock.hour), uint8_t(clock.minute), uint8_t(clock.second)));
  }
};

// The weather as the first pixel: red = temperature, green = low, blue = high (0 if unknown); second pixel: the
// length of the condition.
class TestWeatherView : public WeatherView {
 public:
  void render(Canvas &canvas, const WeatherData &weather, const ViewContext &ctx) override {
    auto value = [](float v) { return std::isnan(v) ? uint8_t(0) : uint8_t(std::lround(v)); };
    canvas.clear(Rgb::hex(0x200000));
    canvas.set(0, 0, Rgb(value(weather.temperature), value(weather.low), value(weather.high)));
    canvas.set(1, 0, Rgb(uint8_t(weather.condition.size()), 0, 0));
  }
};

// Random dots that stay: the effect's state is its canvas, a late mirror has to replay it.
class SparksEffect : public Effect {
 public:
  const char *type() const override { return "sparks"; }
  void render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) override {
    canvas.set(int(rng.next() % uint32_t(canvas.width())), int(rng.next() % uint32_t(canvas.height())),
               Rgb(uint8_t(rng.next()), uint8_t(rng.next()), uint8_t(rng.next())));
  }
};

class FillEffect : public Effect {
 public:
  explicit FillEffect(const Params &params) : color_(Rgb::hex(param_color(params, "color", 0x404040))) {}
  const char *type() const override { return "fill"; }
  void render(Canvas &canvas, uint32_t now_ms, uint32_t dt_ms, Rng &rng) override { canvas.clear(color_); }

 private:
  Rgb color_;
};

inline void test_project_register(Registry &registry) {
  registry.screens().add("test_screen", [](const Params &p, Registry &) -> std::unique_ptr<Screen> {
    return std::unique_ptr<Screen>(new TestScreen(p));
  });
  registry.notifications().add("test_notification", [](const Params &, Registry &) {
    return std::unique_ptr<NotificationScreen>(new TestNotification());
  });
  registry.views<ClockView>().add("test_clock", [](const Params &, Registry &) {
    return std::unique_ptr<ClockView>(new TestClockView());
  });
  registry.views<WeatherView>().add("test_weather", [](const Params &, Registry &) {
    return std::unique_ptr<WeatherView>(new TestWeatherView());
  });
  registry.effects().add("sparks", [](const Params &, Registry &) {
    return std::unique_ptr<Effect>(new SparksEffect());
  });
  registry.effects().add("fill", [](const Params &p, Registry &) -> std::unique_ptr<Effect> {
    return std::unique_ptr<Effect>(new FillEffect(p));
  });
}

// What every test device registers: the core, its modes, the test project.
inline void register_all(Registry &registry) {
  zilloscope_register(registry);
  zilloscope_mode_clock_register(registry);
  zilloscope_mode_weather_register(registry);
  test_project_register(registry);
}

// Screen colours: the slot's index + 1 in red, so that a frame tells which slot drew it.
inline uint32_t slot_color(Slot slot) { return uint32_t(size_t(slot) + 1) << 16; }

// The configuration of a test device, the way the ESPHome binding and the generated configurations write it.
// Modes: "time" (clock), "meteo" (weather), "effects"; effects: "sparks", "fill".
inline void configure(Controller &controller, uint32_t splash_ms = 600) {
  for (size_t i = 0; i < size_t(Slot::COUNT); i++) {
    Params params{{"color", std::to_string(slot_color(Slot(i)))}};
    if (Slot(i) == Slot::SPLASH)
      params["duration_ms"] = std::to_string(splash_ms);
    controller.set_screen(slot_name(Slot(i)), "test_screen", params);
  }
  controller.set_screen(kNotificationSlot, "test_notification", {});
  controller.add_mode("time", "clock", {{"view", "test_clock"}});
  controller.add_mode("meteo", "weather",
                      {{"view", "test_weather"}, {"entity", "weather.home"}, {"low_entity", "sensor.low"}});
  controller.add_mode("effects", "effects", {});
  controller.add_effect("sparks", "sparks", {});
  controller.add_effect("fill", "fill", {{"color", "0x405060"}});
}

inline WallClock noon() {
  WallClock clock;
  clock.valid = true;
  clock.year = 2026;
  clock.month = 11;
  clock.day = 27;
  clock.weekday = 5;
  clock.hour = 12;
  clock.minute = 34;
  clock.second = 56;
  return clock;
}

inline uint32_t frame_hash(const Canvas &canvas) {
  uint32_t hash = 2166136261u;
  const uint8_t *p = canvas.data();
  for (size_t i = 0; i < size_t(canvas.width()) * canvas.height() * 3; i++) {
    hash ^= p[i];
    hash *= 16777619u;
  }
  return hash;
}

}  // namespace zilloscope_test
