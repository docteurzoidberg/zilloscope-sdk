#include "screens.h"

#include <cmath>
#include <cstdio>

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_mode_clock/clock_mode.h"
#include "weather_icons.h"
#include "../zilloscope_mode_weather/weather_mode.h"

namespace zillominee {

using namespace zilloscope;

namespace {

// The Zillominee palette (its original line of colours).
constexpr Rgb kPalette[] = {Rgb::hex(0xa271ff), Rgb::hex(0xff61b2), Rgb::hex(0x61d3e3), Rgb::hex(0x71e392),
                            Rgb::hex(0xebd320), Rgb::hex(0xff7930), Rgb::hex(0xa23000)};
constexpr int kPaletteSize = sizeof(kPalette) / sizeof(kPalette[0]);
constexpr Rgb kWhite = Rgb::hex(0xffffff);
constexpr Rgb kDim = Rgb::hex(0x303030);
constexpr int kLine1 = 1, kLine2 = 9, kLine3 = 17;  // tops of the three text lines (8-bit-hud: 8 pixels high)

void centered(Canvas &canvas, int y, const char *text, Rgb color) {
  canvas.text(canvas.width() / 2, y, fonts::HUD_5, text, color, 1, Align::CENTER);
}

// The colour line along the bottom edge, scrolling.
void color_line(Canvas &canvas, uint32_t now_ms) {
  const int offset = int(now_ms / 80);
  for (int x = 0; x < canvas.width(); x++)
    canvas.set(x, canvas.height() - 1, kPalette[((x + offset) / 5) % kPaletteSize]);
}

// A screen of up to two lines of text and the colour line.
class TextScreen : public Screen {
 public:
  TextScreen(const char *top, const char *bottom, Rgb color, uint32_t duration_ms = 0)
      : top_(top), bottom_(bottom), color_(color), duration_ms_(duration_ms) {}
  void render(Canvas &canvas, const ScreenContext &ctx) override {
    canvas.clear();
    centered(canvas, kLine1 + 3, top_, color_);
    centered(canvas, kLine2 + 3, *ctx.status ? ctx.status : bottom_, kWhite);
    color_line(canvas, ctx.elapsed_ms);
  }
  uint32_t duration_ms() const override { return duration_ms_; }

 private:
  const char *top_, *bottom_;
  Rgb color_;
  uint32_t duration_ms_;
};

class BootScreen : public Screen {
 public:
  void render(Canvas &canvas, const ScreenContext &ctx) override {
    canvas.clear();
    centered(canvas, kLine1 + 3, "ZILLO", kPalette[(ctx.elapsed_ms / 300) % kPaletteSize]);
    // A dot running along the middle line while booting.
    const int x = int(ctx.elapsed_ms / 60) % canvas.width();
    canvas.hline(0, kLine2 + 6, canvas.width(), kDim);
    canvas.set(x, kLine2 + 6, kWhite);
    color_line(canvas, ctx.elapsed_ms);
  }
};

class OfflineScreen : public Screen {
 public:
  void render(Canvas &canvas, const ScreenContext &ctx) override {
    canvas.clear();
    centered(canvas, kLine1 + 3, "OFF", kPalette[5]);
    if ((ctx.elapsed_ms / 500) % 2 == 0)
      centered(canvas, kLine2 + 3, "LINE", kWhite);
    // The colour line, unlit: the card is alive, the device is not.
    for (int x = 0; x < canvas.width(); x++)
      canvas.set(x, canvas.height() - 1, scale(kPalette[(x / 5) % kPaletteSize], 50));
  }
};

class NotificationScreen : public zilloscope::NotificationScreen {
 public:
  bool render(Canvas &canvas, const Notification &notification, const ScreenContext &ctx) override {
    canvas.clear();
    const Rgb color = notification.type == 2 ? kPalette[5] : notification.type == 1 ? kPalette[4] : kPalette[2];
    if (notification.type != 4)
      canvas.fill_rect(0, 0, canvas.width(), 3, color);
    // The text scrolls through once (or for the timeout), 20 pixels per second.
    const char *text = notification.text.c_str();
    const int width = canvas.text_width(fonts::HUD_5, text);
    const int travel = canvas.width() + width;
    const int position = int(uint64_t(ctx.elapsed_ms) * 20 / 1000);
    canvas.text(canvas.width() - position % travel, kLine2 + 1, fonts::HUD_5, text, kWhite);
    color_line(canvas, ctx.elapsed_ms);
    return notification.timeout_ms ? ctx.elapsed_ms < notification.timeout_ms : position < travel;
  }
};

class ClockView : public zilloscope::ClockView {
 public:
  void render(Canvas &canvas, const WallClock &clock, const ViewContext &ctx) override {
    canvas.clear();
    char text[12];  // room for any int8_t: the compiler cannot know the range
    if (clock.valid)
      std::snprintf(text, sizeof(text), "%02d%c%02d", clock.hour, clock.second % 2 ? ' ' : ':', clock.minute);
    else
      std::snprintf(text, sizeof(text), "--:--");
    centered(canvas, kLine2 - 1, text, kWhite);
    // Seconds: a bar under the time.
    if (clock.valid)
      canvas.hline(2, kLine3 + 2, (canvas.width() - 4) * clock.second / 59, kPalette[2]);
    color_line(canvas, ctx.now_ms);
  }
};

// Weather: the animated icon (Megazillo's set, redrawn for the Zillominee) on the left, the temperature on the right.
class WeatherView : public zilloscope::WeatherView {
 public:
  void render(Canvas &canvas, const WeatherData &weather, const ViewContext &ctx) override {
    canvas.clear();
    draw_weather_icon(canvas, kIconX, kIconY, weather.condition, ctx.now_ms);
    char text[12];
    if (std::isnan(weather.temperature))
      std::snprintf(text, sizeof(text), "--");
    else
      std::snprintf(text, sizeof(text), "%d\xc2\xb0", int(std::lround(weather.temperature)));
    // In front of the icon, which may cross it (wind): a black outline keeps it readable.
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++)
        if (dx || dy)
          canvas.text(kTempX + dx, kTempY + dy, fonts::HUD_5, text, Rgb(), 1, Align::CENTER);
    canvas.text(kTempX, kTempY, fonts::HUD_5, text, kPalette[2], 1, Align::CENTER);
    color_line(canvas, ctx.now_ms);
  }

 private:
  static constexpr int kIconX = 10, kIconY = 11;
  static constexpr int kTempX = 28, kTempY = 8;
};

template<class T> std::unique_ptr<T> owned(T *value) { return std::unique_ptr<T>(value); }

}  // namespace

void zillominee_screens_register(Registry &registry) {
  auto &screens = registry.screens();
  screens.add("zillominee_boot", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new BootScreen());
  });
  screens.add("zillominee_splash", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new TextScreen("HELLO", "ZILLO", kPalette[1], 2000));
  });
  screens.add("zillominee_ota", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new TextScreen("OTA", "...", kPalette[3]));
  });
  screens.add("zillominee_stream_waiting", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new TextScreen("E131", "WAIT", kPalette[2]));
  });
  screens.add("zillominee_stream_remote", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new TextScreen("E131", "LIVE", kPalette[3]));
  });
  screens.add("zillominee_offline", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new OfflineScreen());
  });
  registry.notifications().add("zillominee_notification", [](const Params &, Registry &) {
    return owned<zilloscope::NotificationScreen>(new NotificationScreen());
  });
  registry.views<zilloscope::ClockView>().add("zillominee_clock", [](const Params &, Registry &) {
    return owned<zilloscope::ClockView>(new ClockView());
  });
  registry.views<zilloscope::WeatherView>().add("zillominee_meteo", [](const Params &, Registry &) {
    return owned<zilloscope::WeatherView>(new WeatherView());
  });
}

}  // namespace zillominee
