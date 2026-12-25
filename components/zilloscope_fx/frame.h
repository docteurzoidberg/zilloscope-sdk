#pragma once
// A frame in floats, for soft scenes on a display of any size: lights are blended as they are, may add up past 255,
// and everything is rounded once, when the frame goes to the canvas. The pen (pen.h) rounds and bounds every pixel it
// draws: right for pixel art, and cheaper, but there faint lights that add up lose their fractions, and a bright one
// its excess. Coordinates are rounded to the nearest pixel, as fx::round_js; the pen cuts them toward zero.
#include <algorithm>
#include <cstdint>
#include <vector>

#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_gfx/drawing.h"
#include "fx.h"

namespace zilloscope {
namespace fx {

class Frame {
 public:
  // light: three floats a pixel, w * h pixels, kept by the scene from a step to the next (no allocation per frame).
  Frame(std::vector<float> &light, int w, int h) : d_(light.data()), w_(w), h_(h) {}
  int width() const { return w_; }
  // At a pixel that is on the display: nothing is checked.
  void put(int x, int y, const Colorf &c) {
    float *p = d_ + (y * w_ + x) * 3;
    p[0] = c.r, p[1] = c.g, p[2] = c.b;
  }
  // Outside, and at a coordinate that is not a number, these draw nothing.
  void set(float x, float y, const Colorf &c) { mix(x, y, c, 1); }
  void mix(float x, float y, const Colorf &c, float a) {
    float *p = at_(x, y);
    if (p == nullptr || a <= 0)
      return;
    a = std::min(1.0f, a);
    p[0] += (c.r - p[0]) * a, p[1] += (c.g - p[1]) * a, p[2] += (c.b - p[2]) * a;
  }
  void add(float x, float y, const Colorf &c, float a) {
    float *p = at_(x, y);
    if (p == nullptr)
      return;
    p[0] += c.r * a, p[1] += c.g * a, p[2] += c.b * a;
  }
  // A drawing in letters (drawing.h) or its mirror image, its top left corner at the whole pixel under (x, y).
  void draw(const Drawing &drawing, const Inks &inks, float x, float y, bool mirrored = false) {
    const int x0 = int(floor(x)), y0 = int(floor(y));
    for (int j = 0; j < drawing.h; j++)
      for (int i = 0; i < drawing.w; i++) {
        const char key = drawing.rows[j][i];
        if (key != '.')
          set(float(x0 + (mirrored ? drawing.w - 1 - i : i)), float(y0 + j), colorf(inks.of[uint8_t(key) & 127]));
      }
  }
  // Rounded and bounded, to a canvas of the same size.
  void out(Canvas &canvas) const {
    uint8_t *o = canvas.data();
    for (int i = 0; i < w_ * h_ * 3; i++)
      o[i] = uint8_t(std::clamp(round_js(d_[i]), 0, 255));
  }

 private:
  // The pixel at (x, y) rounded as round_js, nullptr outside. Bounded before the conversion, on the same float that
  // round_js rounds: a coordinate that is not finite (NaN, an infinity) is outside, where int() of it differs between
  // the ESP32, the PC and WebAssembly.
  float *at_(float x, float y) {
    const float rx = x + 0.5f, ry = y + 0.5f;
    if (!(rx >= 0 && rx < w_ && ry >= 0 && ry < h_))
      return nullptr;
    return d_ + (int(ry) * w_ + int(rx)) * 3;
  }
  float *d_;
  int w_, h_;
};

}  // namespace fx
}  // namespace zilloscope
