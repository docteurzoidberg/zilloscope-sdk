#include "ota_stream.h"

#include "../zilloscope_fonts/fonts.h"
#include "style.h"

namespace megazillo {

using namespace zilloscope;

namespace {

void draw_stream_placeholder(Canvas &canvas, uint64_t now_ms, bool waiting) {
  canvas.clear();
  canvas.text(canvas.width() / 2, 14, fonts::PRESS_START_8, "E1.31 STREAM", kAmber, 2, Align::CENTER);
  canvas.text(canvas.width() / 2, 42, fonts::PRESS_START_8, waiting ? "WAITING FOR SOURCE" : "LIVE ON THE DEVICE",
              kKhaki, 1, Align::CENTER);
  // A slow scan line, so that the placeholder is not mistaken for a frozen frame.
  const int y = int(now_ms / 40 % uint32_t(canvas.height()));
  canvas.fill_rect(0, y, canvas.width(), 1, kKhaki);
}

}  // namespace

void StreamWaitingScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  draw_stream_placeholder(canvas, ctx.elapsed_ms, true);
}

void StreamRemoteScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  draw_stream_placeholder(canvas, ctx.elapsed_ms, false);
}

}  // namespace megazillo
