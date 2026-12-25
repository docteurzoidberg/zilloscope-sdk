#include "ota.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/look.h"

namespace zillominee {

using namespace zilloscope;
using fx::kDimKhaki;
using fx::kKhaki;
using fx::kWhite;

namespace {

constexpr Rgb kAmber = Rgb::hex(0xffb030);
constexpr Rgb kDone = Rgb::hex(0x50e66e), kError = Rgb::hex(0xff321e);

// Linear mix of two colours, f from 0 to 1.
Rgb blend(Rgb a, Rgb b, float f) {
  return mix(a, b, uint8_t(std::lround(std::fmin(1.0f, std::fmax(0.0f, f)) * 255)));
}

}  // namespace

void OtaScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  canvas.clear();
  const bool done = std::strcmp(ctx.status, "DONE") == 0, error = std::strcmp(ctx.status, "ERROR") == 0;
  const Rgb color = done ? kDone : error ? kError : kAmber;
  canvas.text(canvas.width() / 2, 0, fonts::HUD_5, done ? "OK" : error ? "ERR" : "OTA", color, 1, Align::CENTER);
  canvas.rect(1, 9, 33, 7, kDimKhaki);
  // The fill, the cell at its edge in proportion, and a shine running along it every 1.1 s.
  const float fill = ctx.progress * 31;
  const float shine_x = float(ctx.elapsed_ms % 1125) / 25 - 7;
  for (int x = 0; x < 31; x++) {
    const float k = std::fmin(1.0f, fill - float(x));
    if (k <= 0)
      continue;
    const float shine = std::fmax(0.0f, 1 - std::fabs(float(x) - shine_x) / 3);
    const Rgb c = blend(scale(color, uint8_t(std::lround(k * 255))), kWhite, done || error ? 0 : shine * 0.6f * k);
    canvas.vline(2 + x, 10, 5, c);
  }
  char text[8];
  std::snprintf(text, sizeof(text), "%d%%", int(ctx.progress * 100));
  canvas.text(canvas.width() / 2, 16, fonts::HUD_5, text, kKhaki, 1, Align::CENTER);
}

void register_ota_screen(Registry &registry) { registry.screens().add<OtaScreen>("zillominee_ota"); }

}  // namespace zillominee
