#include "notification.h"

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/look.h"

namespace megazillo {

using namespace zilloscope;
using fx::kLegacy;

bool NotificationScreen::render(Canvas &canvas, const Notification &notification, const ScreenContext &ctx) {
  const uint64_t elapsed_ms = ctx.elapsed_ms;
  canvas.clear();
  const char *label = nullptr;
  Rgb color = kLegacy[2];
  switch (notification.type) {
    case 1: label = "WARNING"; color = kLegacy[4]; break;
    case 2: label = "ALERT"; color = kLegacy[5]; break;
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
    const int chip = text_width(fonts::PIXELMIX_8, label) + 12;
    canvas.fill_rect(canvas.width() / 2 - chip / 2, 0, chip, 12, Rgb());
    canvas.rect(canvas.width() / 2 - chip / 2, 0, chip, 12, color);
    canvas.text(canvas.width() / 2, 2, fonts::PIXELMIX_8, label, color, 1, Align::CENTER);
  } else {
    text_y = 20;
  }
  const char *text = notification.text.c_str();
  constexpr int kScale = 2;
  const int width = text_width(fonts::PRESS_START_8, text, kScale);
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
  fx::color_line(canvas, canvas.height() - 3, 3, elapsed_ms, 8);
  return running;
}

void register_notification_screen(Registry &registry) {
  registry.notifications().add<NotificationScreen>("megazillo_notification");
}

}  // namespace megazillo
