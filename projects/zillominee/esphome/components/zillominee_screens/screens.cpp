#include "screens.h"

#include <cmath>
#include <cstdio>

#include "../zilloscope_fonts/fonts.h"
#include "clock_view.h"
#include "notification.h"
#include "offline.h"
#include "ota_stream.h"
#include "splash.h"
#include "waiting.h"
#include "weather_icons.h"
#include "../zilloscope_mode_weather/weather_mode.h"

namespace zillominee {

using namespace zilloscope;

namespace {

// The Zillominee palette (its original line of colours).
constexpr Rgb kPalette[] = {Rgb::hex(0xa271ff), Rgb::hex(0xff61b2), Rgb::hex(0x61d3e3), Rgb::hex(0x71e392),
                            Rgb::hex(0xebd320), Rgb::hex(0xff7930), Rgb::hex(0xa23000)};
constexpr int kPaletteSize = sizeof(kPalette) / sizeof(kPalette[0]);
// The colour line along the bottom edge, scrolling.
void color_line(Canvas &canvas, uint32_t now_ms) {
  const int offset = int(now_ms / 80);
  for (int x = 0; x < canvas.width(); x++)
    canvas.set(x, canvas.height() - 1, kPalette[((x + offset) / 5) % kPaletteSize]);
}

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
  screens.add("zillominee_splash", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new SplashScreen());
  });
  screens.add("zillominee_waiting", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new WaitingScreen());
  });
  screens.add("zillominee_ota", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new OtaScreen());
  });
  screens.add("zillominee_stream_waiting", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new StreamWaitingScreen());
  });
  screens.add("zillominee_stream_remote", [](const Params &, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new StreamRemoteScreen());
  });
  screens.add("zillominee_offline", [](const Params &params, Registry &) -> std::unique_ptr<Screen> {
    return owned<Screen>(new OfflineScreen(params));
  });
  registry.notifications().add("zillominee_notification", [](const Params &params, Registry &) {
    return owned<zilloscope::NotificationScreen>(new NotificationScreen(params));
  });
  registry.views<zilloscope::ClockView>().add("zillominee_clock", [](const Params &params, Registry &) {
    return owned<zilloscope::ClockView>(new ClockView(params));
  });
  registry.views<zilloscope::WeatherView>().add("zillominee_meteo", [](const Params &, Registry &) {
    return owned<zilloscope::WeatherView>(new WeatherView());
  });
}

}  // namespace zillominee
