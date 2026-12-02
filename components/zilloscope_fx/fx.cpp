#include "fx.h"

#include <cmath>
#include <cstring>

#include "mini_font.h"

namespace zilloscope {
namespace fx {

namespace {

// sin(i * pi / 128) for i in 0..255, as float and as int8 (x 127), written out rather than computed at start-up:
// std::sin is not bit-exact across platforms, and the ESP32 and the WebAssembly mirrors must draw the same pixels.
// Generated once with Python (math.sin in double, rounded to float).
constexpr float kSin[256] = {
    0.0f, 0.024541229f, 0.0490676761f, 0.0735645667f, 0.0980171412f, 0.122410677f, 0.146730468f, 0.170961887f,
    0.195090324f, 0.219101235f, 0.242980182f, 0.266712755f, 0.290284663f, 0.313681751f, 0.336889863f, 0.359895051f,
    0.382683426f, 0.405241311f, 0.427555084f, 0.449611336f, 0.471396744f, 0.492898196f, 0.514102757f, 0.534997642f,
    0.555570245f, 0.575808167f, 0.59569931f, 0.615231574f, 0.634393275f, 0.653172851f, 0.671558976f, 0.689540565f,
    0.707106769f, 0.724247098f, 0.740951121f, 0.757208824f, 0.773010433f, 0.78834641f, 0.803207517f, 0.817584813f,
    0.831469595f, 0.84485358f, 0.857728601f, 0.870086968f, 0.881921291f, 0.893224299f, 0.903989315f, 0.914209783f,
    0.923879504f, 0.932992816f, 0.941544056f, 0.949528158f, 0.956940353f, 0.963776052f, 0.970031261f, 0.975702107f,
    0.980785251f, 0.985277653f, 0.989176512f, 0.992479563f, 0.99518472f, 0.997290432f, 0.99879545f, 0.999698818f,
    1.0f, 0.999698818f, 0.99879545f, 0.997290432f, 0.99518472f, 0.992479563f, 0.989176512f, 0.985277653f,
    0.980785251f, 0.975702107f, 0.970031261f, 0.963776052f, 0.956940353f, 0.949528158f, 0.941544056f, 0.932992816f,
    0.923879504f, 0.914209783f, 0.903989315f, 0.893224299f, 0.881921291f, 0.870086968f, 0.857728601f, 0.84485358f,
    0.831469595f, 0.817584813f, 0.803207517f, 0.78834641f, 0.773010433f, 0.757208824f, 0.740951121f, 0.724247098f,
    0.707106769f, 0.689540565f, 0.671558976f, 0.653172851f, 0.634393275f, 0.615231574f, 0.59569931f, 0.575808167f,
    0.555570245f, 0.534997642f, 0.514102757f, 0.492898196f, 0.471396744f, 0.449611336f, 0.427555084f, 0.405241311f,
    0.382683426f, 0.359895051f, 0.336889863f, 0.313681751f, 0.290284663f, 0.266712755f, 0.242980182f, 0.219101235f,
    0.195090324f, 0.170961887f, 0.146730468f, 0.122410677f, 0.0980171412f, 0.0735645667f, 0.0490676761f, 0.024541229f,
    1.22464685e-16f, -0.024541229f, -0.0490676761f, -0.0735645667f, -0.0980171412f, -0.122410677f, -0.146730468f, -0.170961887f,
    -0.195090324f, -0.219101235f, -0.242980182f, -0.266712755f, -0.290284663f, -0.313681751f, -0.336889863f, -0.359895051f,
    -0.382683426f, -0.405241311f, -0.427555084f, -0.449611336f, -0.471396744f, -0.492898196f, -0.514102757f, -0.534997642f,
    -0.555570245f, -0.575808167f, -0.59569931f, -0.615231574f, -0.634393275f, -0.653172851f, -0.671558976f, -0.689540565f,
    -0.707106769f, -0.724247098f, -0.740951121f, -0.757208824f, -0.773010433f, -0.78834641f, -0.803207517f, -0.817584813f,
    -0.831469595f, -0.84485358f, -0.857728601f, -0.870086968f, -0.881921291f, -0.893224299f, -0.903989315f, -0.914209783f,
    -0.923879504f, -0.932992816f, -0.941544056f, -0.949528158f, -0.956940353f, -0.963776052f, -0.970031261f, -0.975702107f,
    -0.980785251f, -0.985277653f, -0.989176512f, -0.992479563f, -0.99518472f, -0.997290432f, -0.99879545f, -0.999698818f,
    -1.0f, -0.999698818f, -0.99879545f, -0.997290432f, -0.99518472f, -0.992479563f, -0.989176512f, -0.985277653f,
    -0.980785251f, -0.975702107f, -0.970031261f, -0.963776052f, -0.956940353f, -0.949528158f, -0.941544056f, -0.932992816f,
    -0.923879504f, -0.914209783f, -0.903989315f, -0.893224299f, -0.881921291f, -0.870086968f, -0.857728601f, -0.84485358f,
    -0.831469595f, -0.817584813f, -0.803207517f, -0.78834641f, -0.773010433f, -0.757208824f, -0.740951121f, -0.724247098f,
    -0.707106769f, -0.689540565f, -0.671558976f, -0.653172851f, -0.634393275f, -0.615231574f, -0.59569931f, -0.575808167f,
    -0.555570245f, -0.534997642f, -0.514102757f, -0.492898196f, -0.471396744f, -0.449611336f, -0.427555084f, -0.405241311f,
    -0.382683426f, -0.359895051f, -0.336889863f, -0.313681751f, -0.290284663f, -0.266712755f, -0.242980182f, -0.219101235f,
    -0.195090324f, -0.170961887f, -0.146730468f, -0.122410677f, -0.0980171412f, -0.0735645667f, -0.0490676761f, -0.024541229f,
};
constexpr int8_t kSin8[256] = {
    0, 3, 6, 9, 12, 16, 19, 22, 25, 28, 31, 34, 37, 40, 43, 46,
    49, 51, 54, 57, 60, 63, 65, 68, 71, 73, 76, 78, 81, 83, 85, 88,
    90, 92, 94, 96, 98, 100, 102, 104, 106, 107, 109, 111, 112, 113, 115, 116,
    117, 118, 120, 121, 122, 122, 123, 124, 125, 125, 126, 126, 126, 127, 127, 127,
    127, 127, 127, 127, 126, 126, 126, 125, 125, 124, 123, 122, 122, 121, 120, 118,
    117, 116, 115, 113, 112, 111, 109, 107, 106, 104, 102, 100, 98, 96, 94, 92,
    90, 88, 85, 83, 81, 78, 76, 73, 71, 68, 65, 63, 60, 57, 54, 51,
    49, 46, 43, 40, 37, 34, 31, 28, 25, 22, 19, 16, 12, 9, 6, 3,
    0, -3, -6, -9, -12, -16, -19, -22, -25, -28, -31, -34, -37, -40, -43, -46,
    -49, -51, -54, -57, -60, -63, -65, -68, -71, -73, -76, -78, -81, -83, -85, -88,
    -90, -92, -94, -96, -98, -100, -102, -104, -106, -107, -109, -111, -112, -113, -115, -116,
    -117, -118, -120, -121, -122, -122, -123, -124, -125, -125, -126, -126, -126, -127, -127, -127,
    -127, -127, -127, -127, -126, -126, -126, -125, -125, -124, -123, -122, -122, -121, -120, -118,
    -117, -116, -115, -113, -112, -111, -109, -107, -106, -104, -102, -100, -98, -96, -94, -92,
    -90, -88, -85, -83, -81, -78, -76, -73, -71, -68, -65, -63, -60, -57, -54, -51,
    -49, -46, -43, -40, -37, -34, -31, -28, -25, -22, -19, -16, -12, -9, -6, -3,
};

int glyph_index(char c) {
  if (c >= 'a' && c <= 'z')
    c = char(c - 32);
  const char *p = std::strchr(MINI_FONT_CHARS, c);
  return p != nullptr && c != '\0' ? int(p - MINI_FONT_CHARS) : -1;
}

inline int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

// The lab's x | 0: truncation toward zero, then bounds checked by the caller.
inline int trunc_i(float v) { return int(v); }

template<typename Put> int draw_text(float x, float y, const char *str, int sx, int sy, Put put) {
  if (sx < 1)
    sx = 1;
  if (sy < 1)
    sy = sx;
  const int x0 = int(std::lround(x)), y0 = int(std::lround(y));
  int cx = x0;
  for (const char *s = str; *s; s++) {
    const int gi = glyph_index(*s);
    if (gi > 0) {
      for (int row = 0; row < 7; row++) {
        const uint8_t bits = MINI_FONT_DATA[gi * 7 + row];
        if (!bits)
          continue;
        for (int col = 0; col < 5; col++) {
          if (!(bits & (16 >> col)))
            continue;
          for (int yy = 0; yy < sy; yy++)
            for (int xx = 0; xx < sx; xx++)
              put(cx + col * sx + xx, y0 + row * sy + yy);
        }
      }
    }
    cx += 6 * sx;
  }
  return cx;
}

}  // namespace

float isin(int a) { return kSin[a & 255]; }
float icos(int a) { return kSin[(a + 64) & 255]; }
int8_t isin8(int a) { return kSin8[a & 255]; }

namespace {
// The table at u / 65536 of a step (u < 256 << 16), interpolated linearly.
float interpolated_sin(uint32_t u) {
  const int i = int(u >> 16);
  const float fraction = float(u & 0xffff) / 65536.0f;
  return kSin[i] + (kSin[(i + 1) & 255] - kSin[i]) * fraction;
}
uint32_t phase_steps(uint32_t phase, uint32_t period) {
  return period == 0 ? 0 : uint32_t(uint64_t(phase % period) * (256u << 16) / period);
}
}  // namespace

float sin_phase(uint32_t phase, uint32_t period) { return interpolated_sin(phase_steps(phase, period)); }
float cos_phase(uint32_t phase, uint32_t period) {
  return interpolated_sin((phase_steps(phase, period) + (64u << 16)) % (256u << 16));
}

int text_width(const char *str, int sx) {
  const int n = int(std::strlen(str));
  return n ? n * 6 * sx - sx : 0;
}

std::vector<uint8_t> gradient(std::initializer_list<Stop> stops_list, int n) {
  std::vector<Stop> stops(stops_list);
  std::vector<uint8_t> lut(size_t(n) * 3);
  if (stops.size() < 2) {  // one stop: its colour everywhere; none: black
    for (int i = 0; i < n && !stops.empty(); i++) {
      lut[i * 3] = stops[0].r;
      lut[i * 3 + 1] = stops[0].g;
      lut[i * 3 + 2] = stops[0].b;
    }
    return lut;
  }
  for (int i = 0; i < n; i++) {
    const float p = n > 1 ? float(i) / float(n - 1) : 0.0f;
    size_t k = 0;
    while (k + 2 < stops.size() && p > stops[k + 1].pos)
      k++;
    const Stop &a = stops[k], &b = stops[k + 1];
    const float span = (b.pos - a.pos) != 0.0f ? (b.pos - a.pos) : 1.0f;
    float t = (p - a.pos) / span;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    lut[i * 3] = uint8_t(std::lround(a.r + (b.r - a.r) * t));
    lut[i * 3 + 1] = uint8_t(std::lround(a.g + (b.g - a.g) * t));
    lut[i * 3 + 2] = uint8_t(std::lround(a.b + (b.b - a.b) * t));
  }
  return lut;
}

Sprite make_sprite(std::initializer_list<const char *> rows, std::initializer_list<Key> colors) {
  Sprite s;
  for (const Key &k : colors) {
    s.keys.push_back(k.key);
    s.palette.insert(s.palette.end(), {k.r, k.g, k.b});
  }
  s.h = int(rows.size());
  s.w = s.h ? int(std::strlen(*rows.begin())) : 0;
  s.data.assign(size_t(s.w) * s.h, 0);
  int y = 0;
  for (const char *row : rows) {
    for (int x = 0; x < s.w && row[x]; x++) {
      if (row[x] == '.')
        continue;
      for (size_t k = 0; k < s.keys.size(); k++)
        if (s.keys[k] == row[x])
          s.data[size_t(y) * s.w + x] = uint8_t(k + 1);
    }
    y++;
  }
  return s;
}

std::vector<uint8_t> make_palette(const Sprite &sprite, std::initializer_list<Key> colors) {
  std::vector<uint8_t> pal = sprite.palette;
  for (const Key &c : colors)
    for (size_t k = 0; k < sprite.keys.size(); k++)
      if (sprite.keys[k] == c.key) {
        pal[k * 3] = c.r;
        pal[k * 3 + 1] = c.g;
        pal[k * 3 + 2] = c.b;
      }
  return pal;
}

void Fb::fill(uint8_t v) { std::memset(p_, v, size_t(size())); }

void Fb::set(float x, float y, int r, int g, int b) {
  if (x < 0 || y < 0 || x >= w_ || y >= h_)
    return;
  uint8_t *q = p_ + (trunc_i(y) * w_ + trunc_i(x)) * 3;
  q[0] = uint8_t(clamp255(r));
  q[1] = uint8_t(clamp255(g));
  q[2] = uint8_t(clamp255(b));
}

void Fb::add(float x, float y, int r, int g, int b) {
  if (x < 0 || y < 0 || x >= w_ || y >= h_)
    return;
  uint8_t *q = p_ + (trunc_i(y) * w_ + trunc_i(x)) * 3;
  q[0] = uint8_t(clamp255(q[0] + r));
  q[1] = uint8_t(clamp255(q[1] + g));
  q[2] = uint8_t(clamp255(q[2] + b));
}

void Fb::max(float x, float y, int r, int g, int b) {
  if (x < 0 || y < 0 || x >= w_ || y >= h_)
    return;
  uint8_t *q = p_ + (trunc_i(y) * w_ + trunc_i(x)) * 3;
  if (r > q[0])
    q[0] = uint8_t(clamp255(r));
  if (g > q[1])
    q[1] = uint8_t(clamp255(g));
  if (b > q[2])
    q[2] = uint8_t(clamp255(b));
}

void Fb::plot(float x, float y, int r, int g, int b, int mode) {
  if (mode == 1)
    add(x, y, r, g, b);
  else if (mode == 2)
    max(x, y, r, g, b);
  else
    set(x, y, r, g, b);
}

void Fb::fill_rect(float x, float y, float w, float h, int r, int g, int b) {
  int x0 = trunc_i(x), y0 = trunc_i(y), x1 = x0 + trunc_i(w), y1 = y0 + trunc_i(h);
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > w_) x1 = w_;
  if (y1 > h_) y1 = h_;
  for (int yy = y0; yy < y1; yy++)
    for (int xx = x0; xx < x1; xx++) {
      uint8_t *q = p_ + (yy * w_ + xx) * 3;
      q[0] = uint8_t(r);
      q[1] = uint8_t(g);
      q[2] = uint8_t(b);
    }
}

void Fb::line(float fx0, float fy0, float fx1, float fy1, int r, int g, int b, int mode) {
  int x0 = int(std::lround(fx0)), y0 = int(std::lround(fy0)), x1 = int(std::lround(fx1)), y1 = int(std::lround(fy1));
  const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (int n = 0; n < 512; n++) {
    plot(float(x0), float(y0), r, g, b, mode);
    if (x0 == x1 && y0 == y1)
      break;
    const int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void Fb::circle(float fcx, float fcy, int rad, int r, int g, int b, int mode) {
  const int cx = int(std::lround(fcx)), cy = int(std::lround(fcy));
  int x = rad, y = 0, err = 1 - rad;
  while (x >= y) {
    plot(cx + x, cy + y, r, g, b, mode);
    plot(cx - x, cy + y, r, g, b, mode);
    plot(cx + x, cy - y, r, g, b, mode);
    plot(cx - x, cy - y, r, g, b, mode);
    if (x != y) {
      plot(cx + y, cy + x, r, g, b, mode);
      plot(cx - y, cy + x, r, g, b, mode);
      plot(cx + y, cy - x, r, g, b, mode);
      plot(cx - y, cy - x, r, g, b, mode);
    }
    y++;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      x--;
      err += 2 * (y - x) + 1;
    }
  }
}

void Fb::fill_circle(float fcx, float fcy, int rad, int r, int g, int b, int mode) {
  const int cx = int(std::lround(fcx)), cy = int(std::lround(fcy));
  const int r2 = rad * rad + rad;
  for (int dy = -rad; dy <= rad; dy++) {
    int dx = rad;
    while (dx > 0 && dx * dx + dy * dy > r2)
      dx--;
    for (int x = -dx; x <= dx; x++)
      plot(cx + x, cy + dy, r, g, b, mode);
  }
}

void Fb::blit(const Sprite &s, float fx, float fy, bool flip_x, const uint8_t *pal) {
  if (pal == nullptr)
    pal = s.palette.data();
  const int x = int(std::lround(fx)), y = int(std::lround(fy));
  for (int sy = 0; sy < s.h; sy++)
    for (int sx = 0; sx < s.w; sx++) {
      const uint8_t v = s.data[size_t(sy) * s.w + sx];
      if (!v)
        continue;
      const int c = (v - 1) * 3;
      set(float(x + (flip_x ? s.w - 1 - sx : sx)), float(y + sy), pal[c], pal[c + 1], pal[c + 2]);
    }
}

void Fb::blit_scaled(const Sprite &s, float fx, float fy, int dw, int dh, bool flip_x, const uint8_t *pal) {
  if (pal == nullptr)
    pal = s.palette.data();
  const int x = int(std::lround(fx)), y = int(std::lround(fy));
  for (int ty = 0; ty < dh; ty++) {
    const int sy = ty * s.h / dh;
    for (int tx = 0; tx < dw; tx++) {
      int sx = tx * s.w / dw;
      if (flip_x)
        sx = s.w - 1 - sx;
      const uint8_t v = s.data[size_t(sy) * s.w + sx];
      if (!v)
        continue;
      const int c = (v - 1) * 3;
      set(float(x + tx), float(y + ty), pal[c], pal[c + 1], pal[c + 2]);
    }
  }
}

int Fb::text(float x, float y, const char *str, int r, int g, int b, int sx, int sy) {
  return draw_text(x, y, str, sx, sy, [&](int px, int py) {
    if (px >= 0 && py >= 0 && px < w_ && py < h_) {
      uint8_t *q = p_ + (py * w_ + px) * 3;
      q[0] = uint8_t(r);
      q[1] = uint8_t(g);
      q[2] = uint8_t(b);
    }
  });
}

int mask_text(uint8_t *mask, int w, int h, float x, float y, const char *str, uint8_t v, int sx, int sy) {
  return draw_text(x, y, str, sx, sy, [&](int px, int py) {
    if (px >= 0 && py >= 0 && px < w && py < h)
      mask[py * w + px] = v;
  });
}

}  // namespace fx
}  // namespace zilloscope
