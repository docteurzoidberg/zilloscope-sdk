#pragma once
// Drawing kit of the effects, ported from the animation lab of Megazillo (design/animations/ in Megazillo's original
// repository) so that its animations port line by line: the same pixel helpers (set, saturating add, per-channel max), Bresenham line,
// midpoint circles, string sprites with palettes, gradient tables, the 256-step sine table and the 5x7 font.
// Everything works on the RGB888 buffer of a Canvas, or on a one-byte mask for text.
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include "../zilloscope_gfx/canvas.h"
#include "../zilloscope_gfx/rng.h"

namespace zilloscope {
namespace fx {

// 256 steps per turn, as isin()/icos() of the lab.
float isin(int a);
float icos(int a);
int8_t isin8(int a);  // -127..127
// Sine and cosine of a fraction of a turn, phase / period (phase taken modulo period), interpolated linearly between
// the 256 steps of the table (error under 1e-4). Unlike std::sin, the same float on the device and in WebAssembly;
// and exact however long a time phase grows, where a float of milliseconds (now_ms / 1500.0f) loses its fraction.
// E.g. sin(now_ms / 1500.0f), a period of 2 pi x 1500 ms: sin_phase(now_ms, 9425).
float sin_phase(uint32_t phase, uint32_t period);
float cos_phase(uint32_t phase, uint32_t period);

// The lab's (now * num / den) | 0 on a millisecond time, exact for any uptime (no float rounding of large times).
inline uint32_t tmul(uint32_t now_ms, uint32_t num, uint32_t den) { return uint32_t(uint64_t(now_ms) * num / den); }

// The lab's Math.round: halves round up (toward +infinity), also for negative values.
inline int round_js(float v) { return int(std::floor(v + 0.5f)); }

// Integer in [0, n) as an int (the lab's rng.below, for signed arithmetic).
inline int below(Rng &rng, int n) { return int(rng.below(uint32_t(n))); }

// Float in [low, high), from one draw of the generator (the lab's rng.range). In float, the 128 largest draws round
// to 1: they are kept just below it, so that int(rangef(rng, 0, n)) is never n (the other draws are unchanged).
inline float rangef(Rng &rng, float low, float high) {
  float unit = rng.next() / 4294967296.0f;
  if (unit >= 1.0f)
    unit = 0x1.fffffep-1f;  // the largest float below 1
  return low + unit * (high - low);
}

// Gradient table of n colours from stops {position 0..1, r, g, b}.
struct Stop {
  float pos;
  uint8_t r, g, b;
};
std::vector<uint8_t> gradient(std::initializer_list<Stop> stops, int n);

// String rows + one colour per key; '.' is transparent.
struct Sprite {
  int w{0}, h{0};
  std::vector<uint8_t> data;     // 0 = transparent, else palette index + 1
  std::vector<uint8_t> palette;  // RGB triplets
  std::vector<char> keys;
};
struct Key {
  char key;
  uint8_t r, g, b;
};
Sprite make_sprite(std::initializer_list<const char *> rows, std::initializer_list<Key> colors);
// Same keys, some colours replaced (colour variants).
std::vector<uint8_t> make_palette(const Sprite &sprite, std::initializer_list<Key> colors);

// The framebuffer of a canvas, with the lab's helpers. Coordinates are rounded down like the lab's "| 0".
class Fb {
 public:
  explicit Fb(Canvas &canvas) : p_(canvas.data()), w_(canvas.width()), h_(canvas.height()) {}
  // Any RGB888 buffer of w x h pixels (static backgrounds built once).
  Fb(uint8_t *pixels, int w, int h) : p_(pixels), w_(w), h_(h) {}
  uint8_t *data() { return p_; }
  int width() const { return w_; }
  int height() const { return h_; }
  int size() const { return w_ * h_ * 3; }

  void fill(uint8_t v);
  void set(float x, float y, int r, int g, int b);
  void add(float x, float y, int r, int g, int b);
  void max(float x, float y, int r, int g, int b);
  // mode: 0 = set, 1 = add, 2 = max
  void plot(float x, float y, int r, int g, int b, int mode);
  void fill_rect(float x, float y, float w, float h, int r, int g, int b);
  void line(float x0, float y0, float x1, float y1, int r, int g, int b, int mode);
  void circle(float cx, float cy, int rad, int r, int g, int b, int mode);
  void fill_circle(float cx, float cy, int rad, int r, int g, int b, int mode);
  void blit(const Sprite &sprite, float x, float y, bool flip_x = false, const uint8_t *palette = nullptr);
  void blit_scaled(const Sprite &sprite, float x, float y, int dw, int dh, bool flip_x = false,
                   const uint8_t *palette = nullptr);
  // 5x7 font, 6 px advance, scale sx x sy. Returns x after the last advance.
  int text(float x, float y, const char *str, int r, int g, int b, int sx = 1, int sy = 0);

 private:
  uint8_t *p_;
  int w_, h_;
};

// Text into a one-byte mask (value written = v), as the lab's drawText with channels = 1.
int mask_text(uint8_t *mask, int w, int h, float x, float y, const char *str, uint8_t v, int sx = 1, int sy = 0);
int text_width(const char *str, int sx = 1);

}  // namespace fx
}  // namespace zilloscope
