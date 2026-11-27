#include "screens.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../zilloscope_fonts/fonts.h"

namespace megazillo {

namespace {

constexpr Rgb kPalette[] = {Rgb::hex(0xa271ff), Rgb::hex(0xff61b2), Rgb::hex(0x61d3e3), Rgb::hex(0x71e392),
                            Rgb::hex(0xebd320), Rgb::hex(0xff7930), Rgb::hex(0xa23000)};
constexpr int kPaletteSize = sizeof(kPalette) / sizeof(kPalette[0]);
constexpr Rgb kAmber = Rgb::hex(0xffb000);
constexpr Rgb kKhaki = Rgb::hex(0x9fbf6f);
constexpr Rgb kDimKhaki = Rgb::hex(0x4a5a32);
constexpr const char *kDays[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
constexpr const char *kMonths[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                   "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

}  // namespace

void draw_color_line(Canvas &canvas, int y, int height, uint32_t now_ms) {
  constexpr int kPixelsPerColor = 8;
  const int offset = int(now_ms / 40);
  for (int x = 0; x < canvas.width(); x++) {
    const Rgb color = kPalette[((x + offset) / kPixelsPerColor) % kPaletteSize];
    canvas.vline(x, y, height, color);
  }
}

void draw_clock(Canvas &canvas, const WallClock &clock, uint32_t now_ms) {
  canvas.clear();
  if (!clock.valid) {
    canvas.text(canvas.width() / 2, 24, fonts::PRESS_START_8, "--:--", kDimKhaki, 4, Align::CENTER);
    return;
  }
  char hours[5], minutes[5];  // room for any int8_t: the compiler cannot know the range
  std::snprintf(hours, sizeof(hours), "%02d", clock.hour);
  std::snprintf(minutes, sizeof(minutes), "%02d", clock.minute);
  constexpr int kScale = 4, kAdvance = 8 * kScale;
  const int x0 = canvas.width() / 2 - 5 * kAdvance / 2 + 2;
  canvas.text(x0, 4, fonts::PRESS_START_8, hours, kAmber, kScale);
  if (clock.second % 2 == 0)
    canvas.text(x0 + 2 * kAdvance, 4, fonts::PRESS_START_8, ":", kAmber, kScale);
  canvas.text(x0 + 3 * kAdvance, 4, fonts::PRESS_START_8, minutes, kAmber, kScale);
  // Seconds: a thin bar under the digits.
  const int bar = (canvas.width() - 32) * clock.second / 59;
  canvas.hline(16, 37, canvas.width() - 32, kDimKhaki);
  canvas.hline(16, 37, bar, kKhaki);
  char date[24];
  std::snprintf(date, sizeof(date), "%s %d %s %d", kDays[clock.weekday % 7], clock.day,
                kMonths[(clock.month + 11) % 12], clock.year);
  canvas.text(canvas.width() / 2, 44, fonts::PIXELMIX_8, date, kKhaki, 1, Align::CENTER);
  draw_color_line(canvas, canvas.height() - 3, 3, now_ms);
}

void draw_weather(Canvas &canvas, const WeatherData &weather, uint32_t now_ms) {
  canvas.clear();
  const std::string &condition = weather.condition;
  draw_weather_icon(canvas, 32, 30, condition, now_ms);
  const float temperature = weather.temperature;
  char text[32];
  if (std::isnan(temperature)) {
    canvas.text(128, 18, fonts::PIXELMIX_8, "NO WEATHER DATA", kDimKhaki, 1, Align::CENTER);
  } else {
    std::snprintf(text, sizeof(text), "%d\xc2\xb0", int(std::lround(temperature)));
    canvas.text(128, 6, fonts::PRESS_START_8, text, kAmber, 3, Align::CENTER);
  }
  std::string label = condition.empty() ? std::string("--") : condition;
  for (auto &c : label)
    c = c == '-' ? ' ' : char(std::toupper(c));
  if (label == "PARTLYCLOUDY")
    label = "PARTLY CLOUDY";
  canvas.text(128, 36, fonts::PIXELMIX_8, label.c_str(), kKhaki, 1, Align::CENTER);
  const float low = weather.low, high = weather.high;
  if (!std::isnan(low) && !std::isnan(high)) {
    std::snprintf(text, sizeof(text), "LOW %d\xc2\xb0  HIGH %d\xc2\xb0", int(std::lround(low)),
                  int(std::lround(high)));
    canvas.text(128, 48, fonts::PIXELMIX_8, text, kDimKhaki, 1, Align::CENTER);
  }
  draw_color_line(canvas, canvas.height() - 2, 2, now_ms);
}

bool draw_notification(Canvas &canvas, const Notification &notification, uint32_t elapsed_ms) {
  canvas.clear();
  const char *label = nullptr;
  Rgb color = kPalette[2];
  switch (notification.type) {
    case 1: label = "WARNING"; color = kPalette[4]; break;
    case 2: label = "ALERT"; color = kPalette[5]; break;
    case 4: break;
    default: label = "INFO"; break;
  }
  int text_y = 24;
  if (label != nullptr) {
    if (notification.type == 2) {  // hazard stripes
      const int shift = int(elapsed_ms / 30);
      for (int y = 0; y < 12; y++)
        for (int x = 0; x < canvas.width(); x++)
          if (((x + y + shift) / 6) % 2 == 0)
            canvas.set(x, y, color);
    } else {
      canvas.fill_rect(0, 0, canvas.width(), 12, scale(color, 70));
    }
    const int chip = canvas.text_width(fonts::PIXELMIX_8, label) + 12;
    canvas.fill_rect(canvas.width() / 2 - chip / 2, 0, chip, 12, Rgb());
    canvas.rect(canvas.width() / 2 - chip / 2, 0, chip, 12, color);
    canvas.text(canvas.width() / 2, 2, fonts::PIXELMIX_8, label, color, 1, Align::CENTER);
  } else {
    text_y = 20;
  }
  const char *text = notification.text.c_str();
  constexpr int kScale = 2;
  const int width = canvas.text_width(fonts::PRESS_START_8, text, kScale);
  bool running;
  if (width <= canvas.width() - 8) {
    canvas.text(canvas.width() / 2, text_y, fonts::PRESS_START_8, text, Rgb::hex(0xffffff), kScale, Align::CENTER);
    running = elapsed_ms < (notification.timeout_ms ? notification.timeout_ms : 4000);
  } else {
    constexpr int kSpeed = 64;  // pixels per second
    const int travel = canvas.width() + width;
    const int position = int(uint64_t(elapsed_ms) * kSpeed / 1000);
    canvas.text(canvas.width() - position % travel, text_y, fonts::PRESS_START_8, text, Rgb::hex(0xffffff), kScale);
    running = notification.timeout_ms ? elapsed_ms < notification.timeout_ms : position < travel;
  }
  draw_color_line(canvas, canvas.height() - 3, 3, elapsed_ms);
  return running;
}

void draw_ota(Canvas &canvas, uint32_t now_ms) {
  canvas.clear();
  canvas.text(canvas.width() / 2, 20, fonts::PRESS_START_8, "UPDATING", kAmber, 2, Align::CENTER);
  const int x = int(now_ms / 10) % (canvas.width() + 40) - 40;
  canvas.fill_rect(x, 44, 40, 4, kKhaki);
}

void draw_stream_placeholder(Canvas &canvas, uint32_t now_ms, bool waiting) {
  canvas.clear();
  canvas.text(canvas.width() / 2, 14, fonts::PRESS_START_8, "E1.31 STREAM", kAmber, 2, Align::CENTER);
  canvas.text(canvas.width() / 2, 42, fonts::PRESS_START_8, waiting ? "WAITING FOR SOURCE" : "LIVE ON THE DEVICE",
              kKhaki, 1, Align::CENTER);
  // A slow scan line, so that the placeholder is not mistaken for a frozen frame.
  const int y = int(now_ms / 40) % canvas.height();
  canvas.fill_rect(0, y, canvas.width(), 1, kKhaki);
}

void draw_offline(Canvas &canvas, uint32_t now_ms, const char *since) {
  canvas.clear();
  // Lattice radio mast on the left.
  constexpr int kTop = 13, kBase = 50, kMast = 30;
  const Rgb mast = Rgb::hex(0x6f8a4a);
  canvas.line(kMast, kTop, kMast - 9, kBase, mast);
  canvas.line(kMast, kTop, kMast + 9, kBase, mast);
  for (int y = kTop + 7, i = 0; y < kBase; y += 7, i++) {
    const int half = 9 * (y - kTop) / (kBase - kTop), next = 9 * (y + 7 - kTop) / (kBase - kTop);
    canvas.hline(kMast - half, y, 2 * half + 1, kDimKhaki);
    if (y + 7 <= kBase)  // zigzag bracing
      canvas.line(i % 2 ? kMast - half : kMast + half, y, i % 2 ? kMast + next : kMast - next, y + 7, kDimKhaki);
  }
  canvas.hline(kMast - 14, kBase, 29, mast);
  canvas.fill_rect(kMast - 1, kTop - 3, 3, 3, kKhaki);
  // Waves searching outwards and fading, then a red cross blinking over them: no signal.
  const uint32_t cycle = now_ms % 2400;
  for (int k = 0; k < 3; k++) {
    const int radius = 7 + 6 * k;
    const int lit = cycle < 1200 && int(cycle / 300) == k ? 255 : 60;
    for (int a = -40; a <= 40; a += 3) {
      const float t = float(a) * 3.14159265f / 180.0f;
      const int dx = int(std::lround(std::cos(t) * radius)), dy = int(std::lround(std::sin(t) * radius));
      canvas.set(kMast + dx, kTop - 2 + dy, scale(kKhaki, uint8_t(lit)));
      canvas.set(kMast - dx, kTop - 2 + dy, scale(kKhaki, uint8_t(lit)));
    }
  }
  if (cycle >= 1200 && (cycle / 300) % 2 == 0) {
    const Rgb red = kPalette[5];
    for (int d = -5; d <= 5; d++) {
      canvas.set(kMast + 14 + d, kTop + 2 + d, red);
      canvas.set(kMast + 15 + d, kTop + 2 + d, red);
      canvas.set(kMast + 14 + d, kTop + 2 - d, red);
      canvas.set(kMast + 15 + d, kTop + 2 - d, red);
    }
  }
  // Text on the right.
  constexpr int kTextX = 122;
  canvas.text(kTextX, 8, fonts::PRESS_START_8, "OFFLINE", kAmber, 2, Align::CENTER);
  canvas.text(kTextX, 28, fonts::PIXELMIX_8, "DEVICE NOT CONNECTED", kKhaki, 1, Align::CENTER);
  if (since != nullptr && *since != '\0')
    canvas.text(kTextX, 40, fonts::PIXELMIX_8, since, kDimKhaki, 1, Align::CENTER);
  // The Zillominee line, unlit, with a slow sweep: the card is alive, the device is not.
  constexpr int kPixelsPerColor = 8;
  const int sweep = int(now_ms / 12) % (canvas.width() + 48) - 24;
  for (int x = 0; x < canvas.width(); x++) {
    const int distance = std::abs(x - sweep);
    const uint8_t level = uint8_t(distance < 24 ? 40 + (24 - distance) * 6 : 40);
    canvas.vline(x, canvas.height() - 3, 3, scale(kPalette[(x / kPixelsPerColor) % kPaletteSize], level));
  }
}

}  // namespace megazillo
