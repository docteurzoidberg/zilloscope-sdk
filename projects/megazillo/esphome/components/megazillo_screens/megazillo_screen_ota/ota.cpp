#include "ota.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/look.h"

namespace megazillo {

using namespace zilloscope;
using fx::kDimKhaki;
using fx::kKhaki;
using fx::kLegacy;

constexpr Rgb kAmber = Rgb::hex(0xffb000);

// The update's title and progress: a bar filling with ctx.progress, a segment sweeping it while the progress is not
// known yet (0), "UPDATED" or "FAILED" at the end (ctx.status "DONE" or "ERROR").
void OtaScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  canvas.clear();
  const bool done = std::strcmp(ctx.status, "DONE") == 0, failed = std::strcmp(ctx.status, "ERROR") == 0;
  const char *title = done ? "UPDATED" : failed ? "FAILED" : "UPDATING";
  const Rgb color = done ? kLegacy[3] : failed ? kLegacy[5] : kAmber;
  canvas.text(canvas.width() / 2, 14, fonts::PRESS_START_8, title, color, 2, Align::CENTER);
  constexpr int kBarX = 16, kBarY = 40, kBarHeight = 4;
  const int bar = canvas.width() - 2 * kBarX;
  canvas.fill_rect(kBarX, kBarY, bar, kBarHeight, kDimKhaki);
  if (ctx.progress > 0 || done || failed) {
    canvas.fill_rect(kBarX, kBarY, int(float(bar) * ctx.progress), kBarHeight, failed ? kLegacy[5] : kKhaki);
    char percent[8];
    std::snprintf(percent, sizeof(percent), "%d %%", int(ctx.progress * 100));
    canvas.text(canvas.width() / 2, 50, fonts::PIXELMIX_8, percent, kKhaki, 1, Align::CENTER);
  } else {
    const int x = int(ctx.elapsed_ms / 10 % uint32_t(bar + 40)) - 40;  // not started yet: a sweeping segment
    for (int i = std::max(0, x); i < std::min(bar, x + 40); i++)
      canvas.vline(kBarX + i, kBarY, kBarHeight, kKhaki);
  }
}

void register_ota_screen(Registry &registry) { registry.screens().add<OtaScreen>("megazillo_ota"); }

}  // namespace megazillo
