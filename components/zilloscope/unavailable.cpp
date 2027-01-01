#include "unavailable.h"

#include <algorithm>

#include "../zilloscope_fonts/fonts.h"
#include "effect.h"

namespace zilloscope {

namespace {

// The lines the screen writes: "NO", then each missing capability's label.
int missing_lines(CapabilityMask missing, const char *lines[], int most) {
  int count = 0;
  lines[count++] = "NO";
  for (size_t i = 0; i < kCapabilityCount && count < most; i++)
    if (missing & capability_bit(Capability(i)))
      lines[count++] = kCapabilityLabels[i];
  return count;
}

// One font, the screens' smallest (every display already has it): twice as large when the lines still fit, as they do
// on a large display (else 1: the lines are cut).
const Font &kFont = fonts::HUD_5;
int scale_for(const Canvas &canvas, const char *const lines[], int count) {
  int widest = 0;
  for (int i = 0; i < count; i++)
    widest = std::max(widest, text_width(kFont, lines[i], 2));
  return widest <= canvas.width() - 2 && count * kFont.line_height * 2 <= canvas.height() - 2 ? 2 : 1;
}

}  // namespace

uint8_t unavailable_pulse(uint64_t now_ms) {
  const uint32_t phase = uint32_t(now_ms % 2000);
  const uint32_t up = phase < 1000 ? phase : 2000 - phase;  // 0 to 1000 and back
  return uint8_t(96 + up * 159 / 1000);
}

Rgb unavailable_color(uint64_t now_ms) {
  const uint8_t level = unavailable_pulse(now_ms);
  return Rgb(level, uint8_t(level * 144 / 255), 0);
}

int draw_missing_labels(Canvas &canvas, int cx, int top, CapabilityMask missing, Rgb color) {
  const char *lines[kCapabilityCount + 1];
  const int count = missing_lines(missing, lines, int(kCapabilityCount) + 1);
  const int scale = scale_for(canvas, lines, count);
  for (int i = 0; i < count; i++)
    canvas.text(cx, top + i * kFont.line_height * scale, kFont, lines[i], color, scale, Align::CENTER);
  return count * kFont.line_height * scale;
}

void draw_crossed_circle(Canvas &canvas, int cx, int cy, int radius, Rgb color) {
  canvas.circle(cx, cy, radius, color);
  const int d = radius * 7 / 10;  // the diagonal, inside the circle
  canvas.line(cx - d, cy + d, cx + d, cy - d, color);
}

void draw_unavailable(Canvas &canvas, CapabilityMask missing, uint64_t now_ms) {
  canvas.clear();
  const Rgb color = unavailable_color(now_ms);
  const char *lines[kCapabilityCount + 1];
  const int count = missing_lines(missing, lines, int(kCapabilityCount) + 1);
  const int text_height = count * kFont.line_height * scale_for(canvas, lines, count);
  // The circle when it fits above the text with a margin: not on a small display.
  const int radius = std::min(int(canvas.width()), int(canvas.height())) / 8;
  const bool icon = radius >= 4 && text_height + 2 * radius + 4 <= canvas.height() - 2;
  const int block = text_height + (icon ? 2 * radius + 4 : 0);
  int top = (canvas.height() - block) / 2;
  if (icon) {
    draw_crossed_circle(canvas, canvas.width() / 2, top + radius, radius, color);
    top += 2 * radius + 4;
  }
  draw_missing_labels(canvas, canvas.width() / 2, top, missing, color);
}

void draw_missing_asset(Canvas &canvas, AssetFileState why, const std::string &name, uint32_t digest, uint64_t now_ms) {
  canvas.clear();
  const Rgb color = unavailable_color(now_ms);
  const char *first = "NO", *second = "FILE";
  if (why == AssetFileState::NO_CARD)
    second = kCapabilityLabels[size_t(Capability::SD)];
  else if (why == AssetFileState::NO_MEMORY)
    second = "MEMORY";
  else if (why != AssetFileState::ABSENT)
    first = "BAD";
  // On one line, twice as large when it fits; on two on a narrow display
  const std::string whole = std::string(first) + " " + second;
  const int room = canvas.width() - 2;
  const bool one_line = text_width(kFont, whole.c_str()) <= room;
  const int scale = one_line && text_width(kFont, whole.c_str(), 2) <= room && canvas.height() >= 6 * kFont.line_height ? 2 : 1;
  std::string file = asset_file_name(name, digest) + ".zsp";
  if (text_width(kFont, file.c_str()) > room)
    file = name;

  const int text_height = (one_line ? 1 : 2) * kFont.line_height * scale + 2 + kFont.line_height;
  const int radius = std::min(int(canvas.width()), int(canvas.height())) / 8;
  const bool icon = radius >= 4 && text_height + 2 * radius + 4 <= canvas.height() - 2;
  const int x = canvas.width() / 2;
  int top = (canvas.height() - text_height - (icon ? 2 * radius + 4 : 0)) / 2;
  if (icon) {
    draw_crossed_circle(canvas, x, top + radius, radius, color);
    top += 2 * radius + 4;
  }
  for (const char *line : {one_line ? whole.c_str() : first, one_line ? nullptr : second})
    if (line != nullptr) {
      canvas.text(x, top, kFont, line, color, scale, Align::CENTER);
      top += kFont.line_height * scale;
    }
  canvas.text(x, top + 2, kFont, file.c_str(), color, 1, Align::CENTER);
}

void Effect::render_unavailable(Canvas &canvas, const EffectContext &ctx, CapabilityMask missing) {
  draw_unavailable(canvas, missing, ctx.now_ms);
}

}  // namespace zilloscope
