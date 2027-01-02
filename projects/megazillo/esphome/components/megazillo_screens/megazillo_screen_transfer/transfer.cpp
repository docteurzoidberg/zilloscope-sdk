#include "transfer.h"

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

namespace {

constexpr Rgb kAmber = Rgb::hex(0xffb000);
// The card, its cut corner at the top right
constexpr int kCardX = 12, kCardY = 16, kCardWidth = 32, kCardHeight = 40, kCut = 8;
constexpr int kTextX = 58, kBarWidth = 120;

int right_of(int y) { return kCardX + kCardWidth - 1 - std::max(0, kCut - (y - kCardY)); }

void draw_card(Canvas &canvas, float progress, Rgb color) {
  const int bottom = kCardY + kCardHeight - 1;
  const int level = bottom - 1 - int(float(kCardHeight - 4) * progress);
  for (int y = kCardY; y <= bottom; y++) {
    const int left = kCardX, right = right_of(y);
    if (y == kCardY || y == bottom) {
      canvas.hline(left, y, right - left + 1, kKhaki);
      continue;
    }
    canvas.set(left, y, kKhaki);
    canvas.set(right, y, kKhaki);
    if (y > level && y < bottom - 1)
      canvas.hline(left + 2, y, right - left - 3, color);
  }
  for (int i = 0; i < 4; i++)  // its contacts
    canvas.fill_rect(kCardX + 4 + i * 5, kCardY + 3, 3, 6, kDimKhaki);
}

// Bytes falling to the card: a column each, at its own pace, from the step's time only
void draw_bytes(Canvas &canvas, uint64_t elapsed_ms) {
  constexpr int kColumns = 5, kFall = 14;
  for (int i = 0; i < kColumns; i++) {
    const int y = int((elapsed_ms / 40 + uint64_t(i * 23)) % uint64_t(kFall + (4 * i) % 7)) - 2;
    if (y >= 0 && y < kCardY - 2)
      canvas.fill_rect(kCardX + 3 + i * 4, y, 2, 2, kAmber);
  }
}

}  // namespace

void TransferScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  canvas.clear();
  const bool done = std::strcmp(ctx.status, "DONE") == 0, failed = std::strcmp(ctx.status, "ERROR") == 0;
  const bool checking = std::strcmp(ctx.status, "CHECKING") == 0;
  const char *title = done ? "READY" : failed ? "FAILED" : checking ? "CHECKING" : "RECEIVING";
  const Rgb color = done ? kLegacy[3] : failed ? kLegacy[5] : kAmber;
  draw_card(canvas, ctx.progress, color);
  if (!done && !failed && !checking)
    draw_bytes(canvas, ctx.elapsed_ms);

  canvas.text(kTextX, 10, fonts::PRESS_START_8, title, color, 1, Align::LEFT);
  canvas.text(kTextX, 24, fonts::PIXELMIX_8, ctx.name, kKhaki, 1, Align::LEFT);
  canvas.fill_rect(kTextX, 38, kBarWidth, 4, kDimKhaki);
  canvas.fill_rect(kTextX, 38, int(float(kBarWidth) * ctx.progress), 4, color);
  char text[24];
  std::snprintf(text, sizeof(text), "%d %%", int(ctx.progress * 100.0f + 0.5f));
  canvas.text(kTextX, 47, fonts::PIXELMIX_8, text, kKhaki, 1, Align::LEFT);
  if (ctx.kilobytes >= 10240)
    std::snprintf(text, sizeof(text), "%u MB", unsigned(ctx.kilobytes / 1024));
  else
    std::snprintf(text, sizeof(text), "%u KB", unsigned(ctx.kilobytes));
  canvas.text(kTextX + kBarWidth - 1, 47, fonts::PIXELMIX_8, text, kDimKhaki, 1, Align::RIGHT);
}

void register_transfer_screen(Registry &registry) { registry.screens().add<TransferScreen>("megazillo_transfer"); }

}  // namespace megazillo
