#pragma once
// A frame in floats, for soft scenes on a display of any size: lights are blended as they are, may add up past 255,
// and everything is rounded once, when the frame goes to the canvas. The pen (pen.h) rounds and bounds every pixel it
// draws: right for pixel art, and cheaper, but there faint lights that add up lose their fractions, and a bright one
// its excess. Coordinates are rounded to the nearest pixel, as fx::round_js; the pen cuts them toward zero.
#include <algorithm>
#include <cmath>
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
  // The whole frame, from a colour at the top toward another at the bottom.
  void fill(const Colorf &top, const Colorf &bottom) {
    for (int y = 0; y < h_; y++) {
      const Colorf c = fx::mix(top, bottom, float(y) / float(h_));
      for (int x = 0; x < w_; x++)
        put(x, y, c);
    }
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
  // A light at a point between pixels, shared between the four around it: a spark glides where add, which rounds its
  // point, makes it jump from an LED to the next.
  void splat(float x, float y, const Colorf &c, float a) {
    if (!(x > -1 && x < w_ && y > -1 && y < h_))
      return;
    const float x0 = floor(x), y0 = floor(y), u = x - x0, v = y - y0;
    light_(int(x0), int(y0), c, a * (1 - u) * (1 - v));
    light_(int(x0) + 1, int(y0), c, a * u * (1 - v));
    light_(int(x0), int(y0) + 1, c, a * (1 - u) * v);
    light_(int(x0) + 1, int(y0) + 1, c, a * u * v);
  }
  // A spot of light that fades to its edge, r away: the pen's glow, without its rounding.
  void glow(float cx, float cy, float r, const Colorf &c, float a) {
    if (!(r > 0.1f && r < 4096 && cx > -r && cx < w_ + r && cy > -r && cy < h_ + r))
      return;
    const int left = std::max(0, int(floor(cx - r))), right = std::min(w_ - 1, int(floor(cx + r)) + 1);
    const int top = std::max(0, int(floor(cy - r))), bottom = std::min(h_ - 1, int(floor(cy + r)) + 1);
    const float per_square = 1 / (r * r);
    for (int y = top; y <= bottom; y++)
      for (int x = left; x <= right; x++) {
        const float dx = float(x) - cx, dy = float(y) - cy, q = 1 - (dx * dx + dy * dy) * per_square;
        if (q > 0)
          light_(x, y, c, a * q * q);
      }
  }
  // A beam of light from the row `top` to the row `bottom`, both included: its middle goes from x0 to x1, its half
  // width from half0 to half1, its light from a0 to a1, and its edges fade over a pixel.
  struct Beam {
    int top, bottom;
    float x0, x1, half0, half1, a0, a1;
  };
  void beam(const Beam &b, const Colorf &c) {
    const float per_row = b.bottom > b.top ? 1 / float(b.bottom - b.top) : 0;
    for (int y = std::max(0, b.top); y <= std::min(h_ - 1, b.bottom); y++) {
      const float t = float(y - b.top) * per_row, middle = lerp(b.x0, b.x1, t), reach = lerp(b.half0, b.half1, t) + 1;
      if (!(reach > 0 && middle + reach > 0 && middle - reach < w_))
        continue;
      const float a = lerp(b.a0, b.a1, t);
      const int left = int(std::max(0.0f, floor(middle - reach))), right = int(std::min(float(w_ - 1), middle + reach));
      for (int x = left; x <= right; x++) {
        const float inside = reach - std::fabs(float(x) - middle);
        if (inside > 0)
          light_(x, y, c, a * std::min(1.0f, inside));
      }
    }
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
  // A text in the 5 x 7 font, each of its pixels sx x sy (text_pixels, fx.h).
  void text(int x, int y, const char *str, int sx, int sy, const Colorf &c) {
    text_pixels(float(x), float(y), str, sx, sy, [&](int px, int py) { set(float(px), float(py), c); });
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
  void light_(int x, int y, const Colorf &c, float a) {
    if (x < 0 || x >= w_ || y < 0 || y >= h_)
      return;
    float *p = d_ + (y * w_ + x) * 3;
    p[0] += c.r * a, p[1] += c.g * a, p[2] += c.b * a;
  }
  float *d_;
  int w_, h_;
};

}  // namespace fx
}  // namespace zilloscope
