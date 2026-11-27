#include "clock_view.h"

#include <cstdio>

#include "../zillominee_effects/kit.h"
#include "../zilloscope_fonts/fonts.h"

namespace zillominee {

using namespace zilloscope;

namespace {

constexpr Rgb kLegacy[] = {Rgb::hex(0xa271ff), Rgb::hex(0xff61b2), Rgb::hex(0x61d3e3), Rgb::hex(0x71e392),
                           Rgb::hex(0xebd320), Rgb::hex(0xff7930), Rgb::hex(0xa23000)};
constexpr int kCell = 7;  // a digit's cell: the widest digit's advance
constexpr int kDialX = 10, kDialY = 12, kDialR = 10;

Rgb color_of(uint32_t rgb) { return Rgb(uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)); }

// Text with its digits centred in cells of kCell pixels, other characters at their own advance. Returns the width.
int fixed_text(Canvas &canvas, int x, int y, const char *text, Rgb color) {
  const Font &font = fonts::HUD_5;
  int pen = x;
  for (const char *p = text; *p; p++) {
    const char one[2] = {*p, 0};
    if (*p >= '0' && *p <= '9') {
      const Glyph &g = font.glyphs[uint8_t(*p) - font.first];
      canvas.text(pen + (kCell - 1 - g.width) / 2 - g.x_offset, y, font, one, color);
      pen += kCell;
    } else {
      pen += canvas.text(pen, y, font, one, color);
    }
  }
  return pen - x;
}
int fixed_width(Canvas &canvas, const char *text) {
  int width = 0;
  for (const char *p = text; *p; p++) {
    const char one[2] = {*p, 0};
    width += *p >= '0' && *p <= '9' ? kCell : canvas.text_width(fonts::HUD_5, one);
  }
  return width;
}

// A hand from the dial's centre, `turn` of a full turn clockwise from 12, `length` pixels long.
void hand(Canvas &canvas, float turn, float length, Rgb color) {
  const float a = turn * 256;
  for (float r = 0; r <= length; r += 0.5f)
    canvas.set(kDialX + fx::round_js(kit::wave(a) * r), kDialY - fx::round_js(kit::wave(a + 64) * r), color);
}

}  // namespace

ClockView::ClockView(const Params &params)
    : analog_style_(param_text(params, "style", "digital") == "analog"),
      scroller_(param_text(params, "scroller", "true") == "true"),
      hour_(color_of(param_color(params, "hour_color", 0xffb030))),
      minute_(color_of(param_color(params, "min_color", 0xffffff))),
      date_(color_of(param_color(params, "date_color", 0x9fbf6f))),
      second_(color_of(param_color(params, "second_color", 0xff503c))) {}

void ClockView::render(Canvas &canvas, const WallClock &clock, const ViewContext &ctx) {
  canvas.clear();
  if (analog_style_)
    analog_(canvas, clock);
  else
    digital_(canvas, clock);
  if (scroller_) {  // the legacy colour line, 5 px per colour, 1 px per 40 ms
    const int offset = int(ctx.now_ms / 40);
    for (int x = 0; x < canvas.width(); x++)
      canvas.set(x, canvas.height() - 1, kLegacy[((x + offset) / 5) % 7]);
  }
}

// Megazillo's clock: hours:minutes, the colon blinking, the seconds bar, the date (day/month).
void ClockView::digital_(Canvas &canvas, const WallClock &clock) {
  const int x0 = (canvas.width() - fixed_width(canvas, "00:00")) / 2;
  if (!clock.valid) {
    fixed_text(canvas, x0, 1, "--:--", scale(minute_, 40));
    return;
  }
  char text[8];
  std::snprintf(text, sizeof(text), "%02d", clock.hour % 100);
  int x = x0 + fixed_text(canvas, x0, 1, text, hour_);
  if (clock.second % 2 == 0)
    canvas.text(x, 1, fonts::HUD_5, ":", hour_);
  x += canvas.text_width(fonts::HUD_5, ":");
  std::snprintf(text, sizeof(text), "%02d", clock.minute % 100);
  fixed_text(canvas, x, 1, text, minute_);
  // The seconds bar: its track at a quarter, lit up to the second.
  canvas.hline(2, 10, canvas.width() - 4, scale(second_, 64));
  canvas.hline(2, 10, (canvas.width() - 4) * clock.second / 59, second_);
  std::snprintf(text, sizeof(text), "%02d/%02d", clock.day % 100, clock.month % 100);
  fixed_text(canvas, (canvas.width() - fixed_width(canvas, text)) / 2, 12, text, date_);
}

// The dial on the left (ticks, hands, the second dot on the rim), the hours over the minutes on the right.
void ClockView::analog_(Canvas &canvas, const WallClock &clock) {
  const Rgb rim = scale(minute_, 30), tick = scale(minute_, 110);
  for (int k = 0; k < 120; k++) {
    const float a = float(k) * 256 / 120;
    canvas.set(kDialX + fx::round_js(kit::wave(a) * kDialR), kDialY - fx::round_js(kit::wave(a + 64) * kDialR), rim);
  }
  for (int k = 0; k < 12; k++) {
    const float a = float(k) * 256 / 12;
    canvas.set(kDialX + fx::round_js(kit::wave(a) * kDialR), kDialY - fx::round_js(kit::wave(a + 64) * kDialR),
               k % 3 ? tick : hour_);
  }
  constexpr int kDigitsX = 22;
  if (!clock.valid) {
    fixed_text(canvas, kDigitsX, 3, "--", scale(hour_, 40));
    fixed_text(canvas, kDigitsX, 14, "--", scale(minute_, 40));
    return;
  }
  const float minutes = float(clock.minute) + float(clock.second) / 60;
  hand(canvas, (float(clock.hour % 12) + minutes / 60) / 12, 5.5f, hour_);
  hand(canvas, minutes / 60, 8.5f, minute_);
  const float s = float(clock.second) * 256 / 60;
  canvas.set(kDialX + fx::round_js(kit::wave(s) * kDialR), kDialY - fx::round_js(kit::wave(s + 64) * kDialR), second_);
  canvas.set(kDialX, kDialY, minute_);
  char text[8];
  std::snprintf(text, sizeof(text), "%02d", clock.hour % 100);
  fixed_text(canvas, kDigitsX, 3, text, hour_);
  std::snprintf(text, sizeof(text), "%02d", clock.minute % 100);
  fixed_text(canvas, kDigitsX, 14, text, minute_);
  if (clock.second % 2 == 0)
    canvas.hline(kDigitsX + 6, 12, 2, hour_);
}

}  // namespace zillominee
