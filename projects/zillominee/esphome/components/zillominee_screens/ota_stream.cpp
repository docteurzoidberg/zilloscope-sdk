#include "ota_stream.h"

#include "../zilloscope_fx/fx.h"
#include "style.h"
#include "../zilloscope_fonts/fonts.h"

namespace zillominee {

using namespace zilloscope;

namespace {

using style::kAmber, style::kKhaki, style::kDimKhaki, style::kWhite;
constexpr Rgb kError = Rgb::hex(0xff321e);

}  // namespace

void StreamWaitingScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  const int w = canvas.width(), h = canvas.height();
  const int scan = int(ctx.elapsed_ms / 60 % uint32_t(h + 10));
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      canvas.set(x, y, scale(style::kLegacy[(x / 5) % style::kLegacySize], y == scan ? 153 : 46));
  const int chip = text_width(fonts::HUD_5, "E1.31") + 4, cx = (w - chip) / 2;
  canvas.fill_rect(cx, 8, chip, 9, Rgb());
  canvas.rect(cx, 8, chip, 9, kAmber);
  canvas.text(w / 2, 9, fonts::HUD_5, "E1.31", kAmber, 1, Align::CENTER);
}

void StreamRemoteScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  canvas.clear();
  const uint64_t t = ctx.elapsed_ms;
  constexpr int kX = 17, kTop = 2;
  // The antenna: a lattice of three levels under a white tip.
  for (int y = kTop + 2; y <= kTop + 10; y++) {
    const int half = (y - kTop - 2) / 3;
    if ((y - kTop) % 3 == 0)
      canvas.hline(kX - half, y, 2 * half + 1, scale(kAmber, 153));
    canvas.set(kX - half, y, kAmber);
    canvas.set(kX + half, y, kAmber);
  }
  canvas.fill_rect(kX - 1, kTop, 3, 2, kWhite);
  // Three waves on each side, lit in turn every 150 ms.
  const int lit = int(t / 150 % 3);
  for (int k = 0; k < 3; k++) {
    const float r = float(4 + 3 * k);
    const Rgb c = scale(kKhaki, k == lit ? 255 : 64);
    for (int a = -50; a <= 50; a += 8) {
      const float u = float(a) * 256 / 360, s = fx::wave(u) * r, co = fx::wave(u + 64) * r;
      canvas.set(kX + fx::round_js(co), kTop + 1 + fx::round_js(s), c);
      canvas.set(kX + fx::round_js(-co), kTop + 1 + fx::round_js(s), c);
    }
  }
  canvas.text(19, 15, fonts::HUD_5, "LIVE", kWhite, 1, Align::CENTER);
  if ((t / 500) % 2 == 0)
    canvas.fill_rect(1, 17, 2, 2, kError);
  style::color_line(canvas, canvas.height() - 1, t, 40);  // the legacy colour line
}

}  // namespace zillominee
