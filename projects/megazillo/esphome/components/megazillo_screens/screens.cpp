#include "screens.h"

#include <memory>

#include "clock_view.h"
#include "notification.h"
#include "offline.h"
#include "ota_stream.h"
#include "splash.h"
#include "waiting.h"
#include "weather_view.h"

namespace megazillo {

using namespace zilloscope;

namespace {

template<class T> std::unique_ptr<T> owned(T *value) { return std::unique_ptr<T>(value); }

}  // namespace

void megazillo_screens_register(Registry &registry) {
  auto &screens = registry.screens();
  screens.add("megazillo_splash", [](const Params &, Registry &) { return owned<Screen>(new SplashScreen()); });
  screens.add("megazillo_waiting", [](const Params &, Registry &) { return owned<Screen>(new WaitingScreen()); });
  screens.add("megazillo_ota", [](const Params &, Registry &) { return owned<Screen>(new OtaScreen()); });
  screens.add("megazillo_stream_waiting",
              [](const Params &, Registry &) { return owned<Screen>(new StreamWaitingScreen()); });
  screens.add("megazillo_stream_remote",
              [](const Params &, Registry &) { return owned<Screen>(new StreamRemoteScreen()); });
  screens.add("megazillo_offline", [](const Params &, Registry &) { return owned<Screen>(new OfflineScreen()); });
  registry.notifications().add("megazillo_notification", [](const Params &, Registry &) {
    return owned<zilloscope::NotificationScreen>(new NotificationScreen());
  });
  registry.views<zilloscope::ClockView>().add("megazillo_clock", [](const Params &, Registry &) {
    return owned<zilloscope::ClockView>(new ClockView());
  });
  registry.views<zilloscope::WeatherView>().add("megazillo_weather", [](const Params &, Registry &) {
    return owned<zilloscope::WeatherView>(new WeatherView());
  });
}

}  // namespace megazillo
