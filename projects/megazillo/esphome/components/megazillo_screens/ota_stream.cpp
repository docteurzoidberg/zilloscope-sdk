#include "ota_stream.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../zilloscope_fonts/fonts.h"
#include "style.h"

namespace megazillo {

using namespace zilloscope;

// The update's title and progress: a bar filling with ctx.progress, a segment sweeping it while the progress is not
// known yet (0), "UPDATED" or "FAILED" at the end (ctx.status "DONE" or "ERROR").
void OtaScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  canvas.clear();
  const bool done = std::strcmp(ctx.status, "DONE") == 0, failed = std::strcmp(ctx.status, "ERROR") == 0;
  const char *title = done ? "UPDATED" : failed ? "FAILED" : "UPDATING";
  const Rgb color = done ? kPalette[3] : failed ? kPalette[5] : kAmber;
  canvas.text(canvas.width() / 2, 14, fonts::PRESS_START_8, title, color, 2, Align::CENTER);
  constexpr int kBarX = 16, kBarY = 40, kBarHeight = 4;
  const int bar = canvas.width() - 2 * kBarX;
  canvas.fill_rect(kBarX, kBarY, bar, kBarHeight, kDimKhaki);
  if (ctx.progress > 0 || done || failed) {
    canvas.fill_rect(kBarX, kBarY, int(float(bar) * ctx.progress), kBarHeight, failed ? kPalette[5] : kKhaki);
    char percent[8];
    std::snprintf(percent, sizeof(percent), "%d %%", int(ctx.progress * 100));
    canvas.text(canvas.width() / 2, 50, fonts::PIXELMIX_8, percent, kKhaki, 1, Align::CENTER);
  } else {
    const int x = int(ctx.elapsed_ms / 10 % uint32_t(bar + 40)) - 40;  // not started yet: a sweeping segment
    for (int i = std::max(0, x); i < std::min(bar, x + 40); i++)
      canvas.vline(kBarX + i, kBarY, kBarHeight, kKhaki);
  }
}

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
