#include "screens.h"

#include <memory>

#include "clock_view.h"
#include "offline.h"
#include "weather_view.h"

namespace megazillo {

using namespace zilloscope;

void megazillo_screens_register(Registry &registry) {
  auto &screens = registry.screens();
  screens.add<OfflineScreen>("megazillo_offline");
  registry.views<zilloscope::ClockView>().add<ClockView>("megazillo_clock");
  registry.views<zilloscope::WeatherView>().add<WeatherView>("megazillo_weather");
}

}  // namespace megazillo
