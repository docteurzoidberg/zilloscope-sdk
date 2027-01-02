#include "unavailable.h"

#include <cstring>

#include "../zilloscope_fonts/fonts.h"

namespace megazillo {

using namespace zilloscope;

namespace {

const Font &kFont = fonts::HUD_5;
constexpr int kRadius = 8, kUnderCircle = 4;
constexpr int kRoomX = 190, kRoomY = 62;  // a margin of a pixel

// 96 to 255 and back, every 2 s
Rgb pulsing_amber(uint64_t now_ms) {
  const uint32_t phase = uint32_t(now_ms % 2000);
  const uint32_t up = phase < 1000 ? phase : 2000 - phase;
  const uint8_t level = uint8_t(96 + up * 159 / 1000);
  return Rgb(level, uint8_t(level * 144 / 255), 0);
}

struct Line {
  const char *text;
  int scale, gap;  // gap: above it
};

void draw(Canvas &canvas, const Line lines[], int count, Rgb color) {
  int height = 0;
  for (int i = 0; i < count; i++)
    height += lines[i].gap + kFont.line_height * lines[i].scale;
  const bool circle = height + 2 * kRadius + kUnderCircle <= kRoomY;
  const int x = canvas.width() / 2;
  int y = (canvas.height() - height - (circle ? 2 * kRadius + kUnderCircle : 0)) / 2;
  if (circle) {
    constexpr int kDiagonal = kRadius * 7 / 10;  // inside it
    canvas.circle(x, y + kRadius, kRadius, color);
    canvas.line(x - kDiagonal, y + kRadius + kDiagonal, x + kDiagonal, y + kRadius - kDiagonal, color);
    y += 2 * kRadius + kUnderCircle;
  }
  for (int i = 0; i < count; i++) {
    y += lines[i].gap;
    canvas.text(x, y, kFont, lines[i].text, color, lines[i].scale, Align::CENTER);
    y += kFont.line_height * lines[i].scale;
  }
}

}  // namespace

void UnavailableScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  canvas.clear();
  const Rgb color = pulsing_amber(ctx.elapsed_ms);
  if (ctx.missing == 0) {
    const char *what = std::strcmp(ctx.status, "NO CARD") == 0 ? "NO SD CARD" : ctx.status;
    const char *file = text_width(kFont, ctx.file) <= kRoomX ? ctx.file : ctx.name;
    const Line lines[] = {{what, 2, 0}, {file, 1, 2}};
    draw(canvas, lines, 2, color);
    return;
  }
  Line lines[kCapabilityCount + 1] = {{"NO", 1, 0}};
  int count = 1;
  for (size_t i = 0; i < kCapabilityCount; i++)
    if (ctx.missing & capability_bit(Capability(i)))
      lines[count++] = {kCapabilityLabels[i], 1, 0};
  if (count * kFont.line_height * 2 <= kRoomY)
    for (int i = 0; i < count; i++)
      lines[i].scale = 2;
  draw(canvas, lines, count, color);
}

void register_unavailable_screen(Registry &registry) {
  registry.screens().add<UnavailableScreen>("megazillo_unavailable");
}

}  // namespace megazillo
