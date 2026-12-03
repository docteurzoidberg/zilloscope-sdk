#include "weather_icons.h"

#include <cmath>

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/fx.h"
#include "../zilloscope_mode_weather/weather_mode.h"

namespace zillominee {

using namespace zilloscope;

namespace {

constexpr Rgb kSun = Rgb::hex(0xffc020);
constexpr Rgb kSunLight = Rgb::hex(0xffe080);
constexpr Rgb kMoon = Rgb::hex(0xf0e8b0);
constexpr Rgb kCloud = Rgb::hex(0xc8d0d8);
constexpr Rgb kDarkCloud = Rgb::hex(0x707880);
constexpr Rgb kRain = Rgb::hex(0x3c8cff);
constexpr Rgb kSnow = Rgb::hex(0xf0f8ff);
constexpr Rgb kBolt = Rgb::hex(0xfff060);

// A disc of radius r and eight rays turning around it.
void sun(Canvas &c, int cx, int cy, int r, uint32_t now_ms) {
  for (int i = 0; i < 8; i++) {
    const uint32_t phase = now_ms % 4000 + uint32_t(i) * 500;  // a turn in 4 s, rays an eighth of a turn apart
    const float ca = fx::cos_phase(phase, 4000), sa = fx::sin_phase(phase, 4000);
    c.line(cx + int(std::lround(ca * (r + 2))), cy + int(std::lround(sa * (r + 2))),
           cx + int(std::lround(ca * (r + 3))), cy + int(std::lround(sa * (r + 3))), kSun);
  }
  c.fill_circle(cx, cy, r, kSun);
  c.set(cx - 1, cy - 1, kSunLight);
  c.set(cx - 2, cy - 1, kSunLight);
  c.set(cx - 1, cy - 2, kSunLight);
}

// A cloud about 12 x 8 pixels, flat at the bottom, centred on (cx, cy).
void cloud(Canvas &c, int cx, int cy, Rgb color) {
  c.fill_circle(cx - 3, cy + 1, 2, color);
  c.fill_circle(cx + 1, cy - 1, 3, color);
  c.fill_circle(cx + 4, cy + 1, 2, color);
  c.fill_rect(cx - 5, cy + 1, 11, 3, color);
}

// Drops (or flakes) falling under a cloud: `count` columns across 13 pixels, over 9 pixels from `top`.
void drops(Canvas &c, int cx, int top, uint32_t now_ms, int count, int pixels_per_s, Rgb color, bool flakes) {
  for (int i = 0; i < count; i++) {
    const int x = cx - 6 + (i * 5) % 13;
    const int y = top + int((uint64_t(now_ms) * pixels_per_s / 1000 + i * 4) % 9);
    if (flakes)
      c.set(x, y, color);
    else
      c.vline(x, y, 2, color);
  }
}

}  // namespace

void draw_weather_icon(Canvas &c, int cx, int cy, const std::string &condition, uint32_t now_ms) {
  const int drift = int(std::lround(fx::sin_phase(now_ms, 9425) * 1.4f));  // sin(now_ms / 1500): clouds sway by a pixel
  const WeatherCondition kind = weather_condition_from_name(condition);
  switch (kind) {
    case WeatherCondition::SUNNY: {
      sun(c, cx, cy, 4, now_ms);
      break;
    }
    case WeatherCondition::CLEAR_NIGHT: {
      c.fill_circle(cx, cy, 6, kMoon);
      c.fill_circle(cx + 3, cy - 2, 5, Rgb());
      for (int i = 0; i < 5; i++) {
        const int x = cx - 9 + (i * 7) % 19, y = cy - 10 + (i * 9) % 21;
        if ((now_ms / 300 + i * 3) % 7 != 0)
          c.set(x, y, Rgb::hex(0xffffff));
      }
      break;
    }
    case WeatherCondition::PARTLYCLOUDY: {
      sun(c, cx - 3, cy - 4, 3, now_ms);
      cloud(c, cx + 2 + drift, cy + 3, kCloud);
      break;
    }
    case WeatherCondition::CLOUDY: {
      cloud(c, cx - 2 + drift, cy - 4, kDarkCloud);
      cloud(c, cx + 2 - drift, cy + 3, kCloud);
      break;
    }
    case WeatherCondition::RAINY:
    case WeatherCondition::POURING: {
      cloud(c, cx + drift, cy - 5, kDarkCloud);
      drops(c, cx, cy + 1, now_ms, kind == WeatherCondition::POURING ? 6 : 4, 14, kRain, false);
      break;
    }
    case WeatherCondition::SNOWY:
    case WeatherCondition::SNOWY_RAINY:
    case WeatherCondition::HAIL: {
      cloud(c, cx + drift, cy - 5, kCloud);
      drops(c, cx, cy + 1, now_ms, 5, 5, kSnow, true);
      if (kind == WeatherCondition::SNOWY_RAINY)
        drops(c, cx + 2, cy + 1, now_ms + 500, 2, 14, kRain, false);
      break;
    }
    case WeatherCondition::LIGHTNING:
    case WeatherCondition::LIGHTNING_RAINY: {
      cloud(c, cx + drift, cy - 5, kDarkCloud);
      if ((now_ms / 120) % 12 < 3) {
        c.line(cx + 1, cy, cx - 2, cy + 5, kBolt);
        c.line(cx - 2, cy + 5, cx + 1, cy + 5, kBolt);
        c.line(cx + 1, cy + 5, cx - 1, cy + 10, kBolt);
      }
      if (kind == WeatherCondition::LIGHTNING_RAINY)
        drops(c, cx + 4, cy + 1, now_ms, 3, 14, kRain, false);
      break;
    }
    case WeatherCondition::FOG: {
      for (int i = 0; i < 5; i++) {
        // sin(now_ms / 900 + i)
        const int shift = int(std::lround(fx::sin_phase(now_ms % 5655 + uint32_t(i) * 900, 5655) * 2));
        c.hline(cx - 8 + shift, cy - 6 + i * 3, 15, scale(kCloud, uint8_t(200 - i * 25)));
      }
      break;
    }
    case WeatherCondition::WINDY:
    case WeatherCondition::WINDY_VARIANT: {
      // Gusts crossing the whole display from left to right (the temperature is drawn over them).
      const int span = c.width() + 8;
      for (int i = 0; i < 4; i++) {
        const int start = int((now_ms / 30 + i * 13) % span) - 8;
        c.hline(start, cy - 6 + i * 4, 8, kCloud);
      }
      break;
    }
    case WeatherCondition::EXCEPTIONAL:
    case WeatherCondition::UNKNOWN: {
      c.circle(cx, cy, 7, kDarkCloud);
      c.text(cx, cy - 4, fonts::HUD_5, "?", kCloud, 1, Align::CENTER);
      break;
    }
  }
}

}  // namespace zillominee
