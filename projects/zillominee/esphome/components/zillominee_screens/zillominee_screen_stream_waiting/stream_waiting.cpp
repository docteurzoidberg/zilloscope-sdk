#include "stream_waiting.h"

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/look.h"

namespace zillominee {

using namespace zilloscope;
using fx::kLegacy;
using fx::kLegacySize;

constexpr Rgb kAmber = Rgb::hex(0xffb030);

void StreamWaitingScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  const int w = canvas.width(), h = canvas.height();
  const int scan = int(ctx.elapsed_ms / 60 % uint32_t(h + 10));
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      canvas.set(x, y, scale(kLegacy[(x / 5) % kLegacySize], y == scan ? 153 : 46));
  const int chip = text_width(fonts::HUD_5, "E1.31") + 4, cx = (w - chip) / 2;
  canvas.fill_rect(cx, 8, chip, 9, Rgb());
  canvas.rect(cx, 8, chip, 9, kAmber);
  canvas.text(w / 2, 9, fonts::HUD_5, "E1.31", kAmber, 1, Align::CENTER);
}

void register_stream_waiting_screen(Registry &registry) {
  registry.screens().add<StreamWaitingScreen>("zillominee_stream_waiting");
}

}  // namespace zillominee
