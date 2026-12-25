#include "clock_view.h"

#include <cstdio>

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/look.h"

namespace megazillo {

using namespace zilloscope;
using fx::kDimKhaki;
using fx::kKhaki;

namespace {

constexpr Rgb kAmber = Rgb::hex(0xffb000);
constexpr const char *kDays[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
constexpr const char *kMonths[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                   "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

}  // namespace

void ClockView::render(Canvas &canvas, const WallClock &clock, const ViewContext &ctx) {
  const uint64_t now_ms = ctx.now_ms;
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
  fx::color_line(canvas, canvas.height() - 3, 3, now_ms, 8);
}

void register_clock_view(Registry &registry) { registry.views<zilloscope::ClockView>().add<ClockView>("megazillo_clock"); }

}  // namespace megazillo
