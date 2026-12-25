#include "screens.h"

#include <memory>

#include "weather_view.h"

namespace megazillo {

using namespace zilloscope;

void megazillo_screens_register(Registry &registry) {
  registry.views<zilloscope::WeatherView>().add<WeatherView>("megazillo_weather");
}

}  // namespace megazillo
