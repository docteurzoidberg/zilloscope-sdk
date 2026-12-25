#include "stream_waiting.h"

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/look.h"

namespace megazillo {

using namespace zilloscope;
using fx::kKhaki;

constexpr Rgb kAmber = Rgb::hex(0xffb000);

void StreamWaitingScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  canvas.clear();
  canvas.text(canvas.width() / 2, 14, fonts::PRESS_START_8, "E1.31 STREAM", kAmber, 2, Align::CENTER);
  canvas.text(canvas.width() / 2, 42, fonts::PRESS_START_8, "WAITING FOR SOURCE", kKhaki, 1, Align::CENTER);
  // A slow scan line, so that the placeholder is not mistaken for a frozen frame.
  canvas.hline(0, int(ctx.elapsed_ms / 40 % uint32_t(canvas.height())), canvas.width(), kKhaki);
}

void register_stream_waiting_screen(Registry &registry) {
  registry.screens().add<StreamWaitingScreen>("megazillo_stream_waiting");
}

}  // namespace megazillo
