#pragma once
// Screens of Megazillo (192 x 64), ported from its own firmware (step M2 of PLAN-SOCLE-COMMUN.md): the drawings below,
// the splash (splash_screen.h, the falling title) and the waiting screen (boot_screen.h, the radar), registered in the
// zilloscope registry by megazillo_screens_register (registry.cpp).
#include <cstdint>
#include <string>

#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope/registry.h"
#include "../zilloscope/types.h"
#include "../zilloscope_mode_weather/weather_mode.h"
#include "../megazillo_effects/kit.h"

namespace megazillo {

// Scrolling multicolor line (Zillominee palette), full width.
void draw_color_line(Canvas &canvas, int y, int height, uint32_t now_ms);
void draw_clock(Canvas &canvas, const WallClock &clock, uint32_t now_ms);
void draw_weather(Canvas &canvas, const WeatherData &weather, uint32_t now_ms);
void draw_weather_icon(Canvas &canvas, int cx, int cy, const std::string &condition, uint32_t now_ms);
// Returns false once the notification is over.
bool draw_notification(Canvas &canvas, const Notification &notification, uint32_t elapsed_ms);
void draw_ota(Canvas &canvas, uint32_t now_ms);
// Stream mode without frames to show: waiting for a source (device and mirrors alike), or live on the device for a
// mirror that cannot get the frames (they come from outside the device: the relay brings them to the cards).
void draw_stream_placeholder(Canvas &canvas, uint32_t now_ms, bool waiting);
// Mirror only: the device does not publish its display state (unavailable in Home Assistant). `since` is an
// optional line such as "SINCE 14:32".
void draw_offline(Canvas &canvas, uint32_t now_ms, const char *since);

// Adds the screens and views of Megazillo to the registry (called by the generated configuration).
void megazillo_screens_register(Registry &registry);

}  // namespace megazillo
