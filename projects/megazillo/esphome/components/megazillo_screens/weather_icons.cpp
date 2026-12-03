// Animated weather icons, drawn procedurally around (cx, cy) in a 64 x 60 area. Conditions are the Home
// Assistant weather states (sunny, partlycloudy, rainy...).
#include "weather_icons.h"

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/fx.h"
#include "../zilloscope_mode_weather/weather_mode.h"

namespace megazillo {

using namespace zilloscope;

namespace {

constexpr Rgb kSun = Rgb::hex(0xffc020);
constexpr Rgb kCloud = Rgb::hex(0xc8d0d8);
constexpr Rgb kDarkCloud = Rgb::hex(0x707880);
constexpr Rgb kRain = Rgb::hex(0x3c8cff);
constexpr Rgb kSnow = Rgb::hex(0xf0f8ff);
constexpr Rgb kBolt = Rgb::hex(0xfff060);

void sun(Canvas &c, int cx, int cy, int r, uint32_t now_ms) {
  for (int i = 0; i < 8; i++) {
    const uint32_t phase = now_ms % 4000 + uint32_t(i) * 500;  // a turn in 4 s, rays an eighth of a turn apart
    const float ca = fx::cos_phase(phase, 4000), sa = fx::sin_phase(phase, 4000);
    c.line(cx + int(ca * (r + 4)), cy + int(sa * (r + 4)), cx + int(ca * (r + 9)), cy + int(sa * (r + 9)), kSun);
  }
  c.fill_circle(cx, cy, r, kSun);
  c.fill_circle(cx - r / 3, cy - r / 3, r / 3, Rgb::hex(0xffe080));
}

void cloud(Canvas &c, int cx, int cy, Rgb color) {
  c.fill_circle(cx - 10, cy + 2, 7, color);
  c.fill_circle(cx + 2, cy - 4, 10, color);
  c.fill_circle(cx + 13, cy + 3, 6, color);
  c.fill_rect(cx - 10, cy + 3, 24, 7, color);
}

void drops(Canvas &c, int cx, int top, uint32_t now_ms, int count, int speed, Rgb color, bool flakes) {
  for (int i = 0; i < count; i++) {
    const int x = cx - 14 + (i * 29) % 30;
    const int y = top + int((uint64_t(now_ms) * speed / 1000 + i * 37) % 22);
    if (flakes) {
      c.set(x, y, color); c.set(x - 1, y, color); c.set(x + 1, y, color); c.set(x, y - 1, color); c.set(x, y + 1, color);
    } else {
      c.vline(x, y, 3, color);
    }
  }
}

}  // namespace

void draw_weather_icon(Canvas &c, int cx, int cy, const std::string &condition, uint32_t now_ms) {
  const int drift = int(fx::sin_phase(now_ms, 9425) * 2);  // sin(now_ms / 1500)
  const WeatherCondition kind = weather_condition_from_name(condition);
  switch (kind) {
    case WeatherCondition::SUNNY: {
      sun(c, cx, cy, 11, now_ms);
      break;
    }
    case WeatherCondition::CLEAR_NIGHT: {
      c.fill_circle(cx, cy, 13, Rgb::hex(0xf0e8b0));
      c.fill_circle(cx + 7, cy - 5, 12, Rgb());
      for (int i = 0; i < 6; i++) {
        const int x = cx - 26 + (i * 41) % 52, y = cy - 22 + (i * 23) % 44;
        if ((now_ms / 300 + i * 3) % 7 != 0)
          c.set(x, y, Rgb::hex(0xffffff));
      }
      break;
    }
    case WeatherCondition::PARTLYCLOUDY: {
      sun(c, cx - 8, cy - 8, 9, now_ms);
      cloud(c, cx + 4 + drift, cy + 6, kCloud);
      break;
    }
    case WeatherCondition::CLOUDY: {
      cloud(c, cx - 6 + drift, cy - 8, kDarkCloud);
      cloud(c, cx + 4 - drift, cy + 4, kCloud);
      break;
    }
    case WeatherCondition::RAINY:
    case WeatherCondition::POURING: {
      cloud(c, cx + drift, cy - 8, kDarkCloud);
      drops(c, cx, cy + 4, now_ms, kind == WeatherCondition::POURING ? 9 : 5, 40, kRain, false);
      break;
    }
    case WeatherCondition::SNOWY:
    case WeatherCondition::SNOWY_RAINY:
    case WeatherCondition::HAIL: {
      cloud(c, cx + drift, cy - 8, kCloud);
      drops(c, cx, cy + 4, now_ms, 5, 14, kSnow, kind != WeatherCondition::HAIL);
      if (kind == WeatherCondition::SNOWY_RAINY)
        drops(c, cx + 3, cy + 4, now_ms + 500, 3, 40, kRain, false);
      break;
    }
    case WeatherCondition::LIGHTNING:
    case WeatherCondition::LIGHTNING_RAINY: {
      cloud(c, cx + drift, cy - 8, kDarkCloud);
      if ((now_ms / 120) % 12 < 3) {
        c.line(cx + 2, cy + 2, cx - 4, cy + 12, kBolt);
        c.line(cx - 4, cy + 12, cx + 3, cy + 12, kBolt);
        c.line(cx + 3, cy + 12, cx - 3, cy + 24, kBolt);
      }
      if (kind == WeatherCondition::LIGHTNING_RAINY)
        drops(c, cx + 8, cy + 4, now_ms, 4, 40, kRain, false);
      break;
    }
    case WeatherCondition::FOG: {
      for (int i = 0; i < 5; i++) {
        const int shift = int(fx::sin_phase(now_ms % 5655 + uint32_t(i) * 900, 5655) * 6);  // sin(now_ms / 900 + i)
        c.hline(cx - 22 + shift, cy - 12 + i * 6, 40, scale(kCloud, uint8_t(200 - i * 25)));
      }
      break;
    }
    case WeatherCondition::WINDY:
    case WeatherCondition::WINDY_VARIANT: {
      for (int i = 0; i < 4; i++) {
        const int x = int((now_ms / 12 + i * 23) % 70) - 35;
        c.hline(cx + x - 10, cy - 12 + i * 8, 20, kCloud);
      }
      break;
    }
    case WeatherCondition::EXCEPTIONAL:
    case WeatherCondition::UNKNOWN: {
      c.circle(cx, cy, 18, kDarkCloud);
      c.text(cx, cy - 8, fonts::PRESS_START_8, "?", kCloud, 2, Align::CENTER);
      break;
    }
  }
}

}  // namespace megazillo
