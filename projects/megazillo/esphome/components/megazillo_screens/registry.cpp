// Megazillo's screens and views as types of the zilloscope registry: thin adapters around its drawings (screens.h),
// which are unchanged, so that the port draws the pixels Megazillo drew (its witness, tests/megazillo_witness_test.cpp).
#include <memory>

#include "../zilloscope_mode_clock/clock_mode.h"
#include "boot_screen.h"
#include "screens.h"
#include "splash_screen.h"

namespace megazillo {

namespace {

// The falling title, played whole at power-on (5.6 s).
class Splash : public Screen {
 public:
  void start(Canvas &canvas, Rng &rng) override { splash_.start(canvas, rng); }
  void render(Canvas &canvas, const ScreenContext &ctx) override {
    splash_.render(canvas, ctx.elapsed_ms, ctx.dt_ms, ctx.rng);  // a blank frame past its end
  }
  uint32_t duration_ms() const override { return SplashScreen::kDurationMs; }

 private:
  SplashScreen splash_;
};

// The radar, until the Wi-Fi, Home Assistant and the time are there ("STARTING", "SYNCING TIME").
class Waiting : public Screen {
 public:
  void start(Canvas &canvas, Rng &rng) override { boot_.start(canvas, rng); }
  void render(Canvas &canvas, const ScreenContext &ctx) override {
    boot_.render(canvas, ctx.elapsed_ms, ctx.dt_ms, ctx.rng, ctx.status);
  }

 private:
  BootScreen boot_;
};

class Ota : public Screen {
 public:
  void render(Canvas &canvas, const ScreenContext &ctx) override { draw_ota(canvas, ctx.elapsed_ms); }
};

// Stream mode without frames: waiting for a source, or live on the device for a mirror.
class StreamPlaceholder : public Screen {
 public:
  explicit StreamPlaceholder(bool waiting) : waiting_(waiting) {}
  void render(Canvas &canvas, const ScreenContext &ctx) override {
    draw_stream_placeholder(canvas, ctx.elapsed_ms, waiting_);
  }

 private:
  bool waiting_;
};

class Offline : public Screen {
 public:
  void render(Canvas &canvas, const ScreenContext &ctx) override { draw_offline(canvas, ctx.elapsed_ms, ctx.status); }
};

class Notifications : public NotificationScreen {
 public:
  bool render(Canvas &canvas, const Notification &notification, const ScreenContext &ctx) override {
    return draw_notification(canvas, notification, ctx.elapsed_ms);
  }
};

class Clock : public ClockView {
 public:
  void render(Canvas &canvas, const WallClock &clock, const ViewContext &ctx) override {
    draw_clock(canvas, clock, ctx.now_ms);
  }
};

class Weather : public WeatherView {
 public:
  void render(Canvas &canvas, const WeatherData &weather, const ViewContext &ctx) override {
    draw_weather(canvas, weather, ctx.now_ms);
  }
};

template<class T, class U> std::unique_ptr<T> owned(U *value) { return std::unique_ptr<T>(value); }

}  // namespace

void megazillo_screens_register(Registry &registry) {
  auto &screens = registry.screens();
  screens.add("megazillo_splash", [](const Params &, Registry &) { return owned<Screen>(new Splash()); });
  screens.add("megazillo_waiting", [](const Params &, Registry &) { return owned<Screen>(new Waiting()); });
  screens.add("megazillo_ota", [](const Params &, Registry &) { return owned<Screen>(new Ota()); });
  screens.add("megazillo_stream_waiting",
              [](const Params &, Registry &) { return owned<Screen>(new StreamPlaceholder(true)); });
  screens.add("megazillo_stream_remote",
              [](const Params &, Registry &) { return owned<Screen>(new StreamPlaceholder(false)); });
  screens.add("megazillo_offline", [](const Params &, Registry &) { return owned<Screen>(new Offline()); });
  registry.notifications().add("megazillo_notification",
                               [](const Params &, Registry &) { return owned<NotificationScreen>(new Notifications()); });
  registry.views<ClockView>().add("megazillo_clock", [](const Params &, Registry &) { return owned<ClockView>(new Clock()); });
  registry.views<WeatherView>().add("megazillo_weather",
                                    [](const Params &, Registry &) { return owned<WeatherView>(new Weather()); });
}

}  // namespace megazillo
