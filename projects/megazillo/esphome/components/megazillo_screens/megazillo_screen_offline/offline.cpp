#include "offline.h"

#include <cmath>
#include <cstdlib>

#include "../zilloscope_fonts/fonts.h"
#include "../zilloscope_fx/fx.h"
#include "../zilloscope_fx/look.h"

namespace megazillo {

using namespace zilloscope;
using fx::kDimKhaki;
using fx::kKhaki;
using fx::kLegacy;
using fx::kLegacySize;

constexpr Rgb kAmber = Rgb::hex(0xffb000);

void OfflineScreen::render(Canvas &canvas, const ScreenContext &ctx) {
  const uint64_t now_ms = ctx.elapsed_ms;
  const char *since = ctx.status;
  canvas.clear();
  // Lattice radio mast on the left.
  constexpr int kTop = 13, kBase = 50, kMast = 30;
  const Rgb mast = Rgb::hex(0x6f8a4a);
  canvas.line(kMast, kTop, kMast - 9, kBase, mast);
  canvas.line(kMast, kTop, kMast + 9, kBase, mast);
  for (int y = kTop + 7, i = 0; y < kBase; y += 7, i++) {
    const int half = 9 * (y - kTop) / (kBase - kTop), next = 9 * (y + 7 - kTop) / (kBase - kTop);
    canvas.hline(kMast - half, y, 2 * half + 1, kDimKhaki);
    if (y + 7 <= kBase)  // zigzag bracing
      canvas.line(i % 2 ? kMast - half : kMast + half, y, i % 2 ? kMast + next : kMast - next, y + 7, kDimKhaki);
  }
  canvas.hline(kMast - 14, kBase, 29, mast);
  canvas.fill_rect(kMast - 1, kTop - 3, 3, 3, kKhaki);
  // Waves searching outwards and fading, then a red cross blinking over them: no signal.
  const uint32_t cycle = now_ms % 2400;
  for (int k = 0; k < 3; k++) {
    const int radius = 7 + 6 * k;
    const int lit = cycle < 1200 && int(cycle / 300) == k ? 255 : 60;
    for (int a = -40; a <= 40; a += 3) {
      const uint32_t degrees = uint32_t(a + 360);
      const int dx = int(std::lround(fx::cos_phase(degrees, 360) * radius));
      const int dy = int(std::lround(fx::sin_phase(degrees, 360) * radius));
      canvas.set(kMast + dx, kTop - 2 + dy, scale(kKhaki, uint8_t(lit)));
      canvas.set(kMast - dx, kTop - 2 + dy, scale(kKhaki, uint8_t(lit)));
    }
  }
  if (cycle >= 1200 && (cycle / 300) % 2 == 0) {
    const Rgb red = kLegacy[5];
    for (int d = -5; d <= 5; d++) {
      canvas.set(kMast + 14 + d, kTop + 2 + d, red);
      canvas.set(kMast + 15 + d, kTop + 2 + d, red);
      canvas.set(kMast + 14 + d, kTop + 2 - d, red);
      canvas.set(kMast + 15 + d, kTop + 2 - d, red);
    }
  }
  // Text on the right.
  constexpr int kTextX = 122;
  canvas.text(kTextX, 8, fonts::PRESS_START_8, "OFFLINE", kAmber, 2, Align::CENTER);
  canvas.text(kTextX, 28, fonts::PIXELMIX_8, "DEVICE NOT CONNECTED", kKhaki, 1, Align::CENTER);
  if (since != nullptr && *since != '\0')
    canvas.text(kTextX, 40, fonts::PIXELMIX_8, since, kDimKhaki, 1, Align::CENTER);
  // The Zillominee line, unlit, with a slow sweep: the card is alive, the device is not.
  constexpr int kPixelsPerColor = 8;
  const int sweep = int(now_ms / 12 % uint32_t(canvas.width() + 48)) - 24;
  for (int x = 0; x < canvas.width(); x++) {
    const int distance = std::abs(x - sweep);
    const uint8_t level = uint8_t(distance < 24 ? 40 + (24 - distance) * 6 : 40);
    canvas.vline(x, canvas.height() - 3, 3, scale(kLegacy[(x / kPixelsPerColor) % kLegacySize], level));
  }
}

void register_offline_screen(Registry &registry) { registry.screens().add<OfflineScreen>("megazillo_offline"); }

}  // namespace megazillo
