#include "stream_remote.h"

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/fx.h"
#include "../zilloscope_fx/look.h"

namespace zillominee {

using namespace zilloscope;
using fx::kKhaki;
using fx::kWhite;

namespace {

constexpr Rgb kAmber = Rgb::hex(0xffb030);
constexpr Rgb kLive = Rgb::hex(0xff321e);

}  // namespace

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
    canvas.fill_rect(1, 17, 2, 2, kLive);
  fx::color_line(canvas, canvas.height() - 1, 1, t, 5);  // the legacy colour line
}

void register_stream_remote_screen(Registry &registry) {
  registry.screens().add<StreamRemoteScreen>("zillominee_stream_remote");
}

}  // namespace zillominee
