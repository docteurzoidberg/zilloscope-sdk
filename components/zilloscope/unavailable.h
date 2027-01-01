#pragma once
// The core's screen of an effect whose required capabilities are missing (Effect::render_unavailable's default), and
// its parts, for an effect that draws its own: "NO" and the missing capabilities' labels, centred, pulsing slowly, with
// a crossed circle above when the display is tall enough. Drawn from the step's time only: the same everywhere.
#include <cstdint>
#include <string>

#include "../zilloscope_gfx/canvas.h"
#include "asset_loader.h"
#include "capabilities.h"

namespace zilloscope {

// The whole screen: clears the canvas, then draws the parts below.
void draw_unavailable(Canvas &canvas, CapabilityMask missing, uint64_t now_ms);
// The same for an effect whose pack of assets is not there: why ("NO SD CARD", "NO FILE"...), then the name of the file
// to put on the card, or that of the pack alone when it is too long for the display.
void draw_missing_asset(Canvas &canvas, AssetFileState why, const std::string &name, uint32_t digest, uint64_t now_ms);
// The pulse of the screen: 96 to 255 and back, every 2 s.
uint8_t unavailable_pulse(uint64_t now_ms);
// The amber of the screen at that pulse.
Rgb unavailable_color(uint64_t now_ms);
// "NO", then the labels of the missing capabilities (kCapabilityLabels), one per line, centred on (cx, top); in the
// core's smallest font, twice as large when it fits. Returns the height drawn.
int draw_missing_labels(Canvas &canvas, int cx, int top, CapabilityMask missing, Rgb color);
// A circle crossed by a diagonal, centred on (cx, cy).
void draw_crossed_circle(Canvas &canvas, int cx, int cy, int radius, Rgb color);

}  // namespace zilloscope
