#include "canvas.h"

#include <cstdlib>

namespace zilloscope {

namespace {
constexpr uint8_t kDegreeSlot = 127;

uint8_t saturate(int value) { return value > 255 ? 255 : uint8_t(value); }

// The ASCII stand-in of U+2000..U+203F (UTF-8 E2 80 xx, given its last byte), 0 for none: the spaces of French
// typography (narrow no-break space before ; ! ?), dashes, quotes, the ellipsis.
uint8_t typographic(uint8_t last) {
  if ((last & 0xC0) != 0x80)  // not a continuation byte (the text's end, a truncated sequence)
    return 0;
  if (last <= 0x8A || last == 0xAF)  // U+2000..U+200A, U+202F
    return ' ';
  switch (last) {
    case 0x93:  // – —
    case 0x94:
      return '-';
    case 0x98:  // ‘ ’
    case 0x99:
      return '\'';
    case 0x9C:  // “ ”
    case 0x9D:
      return '"';
    case 0xA6:  // …
      return '.';
    default:
      return 0;
  }
}
}  // namespace

Rgb hsv(uint8_t hue, uint8_t saturation, uint8_t value) {
  if (saturation == 0)
    return Rgb(value, value, value);
  const uint8_t region = hue / 43;
  const uint8_t remainder = (hue - region * 43) * 6;
  const uint8_t p = (value * (255 - saturation)) >> 8;
  const uint8_t q = (value * (255 - ((saturation * remainder) >> 8))) >> 8;
  const uint8_t t = (value * (255 - ((saturation * (255 - remainder)) >> 8))) >> 8;
  switch (region) {
    case 0: return Rgb(value, t, p);
    case 1: return Rgb(q, value, p);
    case 2: return Rgb(p, value, t);
    case 3: return Rgb(p, q, value);
    case 4: return Rgb(t, p, value);
    default: return Rgb(value, p, q);
  }
}

Rgb scale(Rgb color, uint8_t factor) {
  return Rgb((color.r * factor) / 255, (color.g * factor) / 255, (color.b * factor) / 255);
}

Rgb mix(Rgb a, Rgb b, uint8_t amount) {
  const int inverse = 255 - amount;
  return Rgb((a.r * inverse + b.r * amount) / 255, (a.g * inverse + b.g * amount) / 255,
             (a.b * inverse + b.b * amount) / 255);
}

Canvas::Canvas(uint16_t width, uint16_t height)
    : width_(width), height_(height), pixels_(size_t(width) * height * 3, 0) {}

void Canvas::clear(Rgb color) {
  for (size_t i = 0; i < pixels_.size(); i += 3) {
    pixels_[i] = color.r;
    pixels_[i + 1] = color.g;
    pixels_[i + 2] = color.b;
  }
}

void Canvas::set(int x, int y, Rgb color) {
  if (x < 0 || y < 0 || x >= width_ || y >= height_)
    return;
  uint8_t *p = &pixels_[(size_t(y) * width_ + x) * 3];
  p[0] = color.r;
  p[1] = color.g;
  p[2] = color.b;
}

Rgb Canvas::get(int x, int y) const {
  if (x < 0 || y < 0 || x >= width_ || y >= height_)
    return Rgb();
  const uint8_t *p = &pixels_[(size_t(y) * width_ + x) * 3];
  return Rgb(p[0], p[1], p[2]);
}

void Canvas::add(int x, int y, Rgb color) {
  if (x < 0 || y < 0 || x >= width_ || y >= height_)
    return;
  uint8_t *p = &pixels_[(size_t(y) * width_ + x) * 3];
  p[0] = saturate(p[0] + color.r);
  p[1] = saturate(p[1] + color.g);
  p[2] = saturate(p[2] + color.b);
}

void Canvas::dim(uint8_t factor) {
  for (auto &channel : pixels_)
    channel = uint8_t((channel * factor) >> 8);
}

void Canvas::fill_rect(int x, int y, int w, int h, Rgb color) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++)
      set(i, j, color);
}

void Canvas::rect(int x, int y, int w, int h, Rgb color) {
  hline(x, y, w, color);
  hline(x, y + h - 1, w, color);
  vline(x, y, h, color);
  vline(x + w - 1, y, h, color);
}

void Canvas::hline(int x, int y, int w, Rgb color) {
  for (int i = x; i < x + w; i++)
    set(i, y, color);
}

void Canvas::vline(int x, int y, int h, Rgb color) {
  for (int j = y; j < y + h; j++)
    set(x, j, color);
}

void Canvas::line(int x0, int y0, int x1, int y1, Rgb color) {
  const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    set(x0, y0, color);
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

void Canvas::circle(int cx, int cy, int r, Rgb color) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    set(cx + x, cy + y, color); set(cx + y, cy + x, color);
    set(cx - y, cy + x, color); set(cx - x, cy + y, color);
    set(cx - x, cy - y, color); set(cx - y, cy - x, color);
    set(cx + y, cy - x, color); set(cx + x, cy - y, color);
    y++;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      x--;
      err += 2 * (y - x) + 1;
    }
  }
}

void Canvas::fill_circle(int cx, int cy, int r, Rgb color) {
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++)
      if (x * x + y * y <= r * r + r)
        set(cx + x, cy + y, color);
}

const Glyph *Canvas::glyph_(const Font &font, const char *&cursor) const {
  uint8_t code = uint8_t(*cursor++);
  const uint8_t next = uint8_t(cursor[0]);
  if (code == 0xC2 && next == 0xB0) {  // UTF-8 degree sign
    cursor++;
    code = kDegreeSlot;
  } else if (code == 0xC2 && (next == 0xA0 || next == 0xAB || next == 0xBB)) {  // no-break space, « »
    cursor++;
    code = next == 0xA0 ? ' ' : '"';
  } else if (code == 0xE2 && next == 0x80 && typographic(uint8_t(cursor[1])) != 0) {
    code = typographic(uint8_t(cursor[1]));
    cursor += 2;
  } else if (code == 0xC3 && (uint8_t(*cursor) & 0xC0) == 0x80) {  // Latin-1 letters (U+00C0..U+00FF): unaccented
    // The fonts have no accents: e for é, è, ê, ë, and so on, so that French text stays readable.
    static constexpr char kLatin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUY?saaaaaaaceeeeiiiidnooooo?ouuuuy?y";
    code = uint8_t(kLatin1[uint8_t(*cursor++) & 0x3F]);
  } else if (code == 0xC5 && (uint8_t(*cursor) == 0x92 || uint8_t(*cursor) == 0x93)) {  // Œ, œ
    code = uint8_t(*cursor++) == 0x92 ? 'O' : 'o';
  } else if (code >= 0x80) {  // other UTF-8 sequences: skip continuation bytes, draw '?'
    while ((uint8_t(*cursor) & 0xC0) == 0x80)
      cursor++;
    code = '?';
  }
  if (code < font.first || code > font.last)
    code = '?' >= font.first && '?' <= font.last ? '?' : font.first;  // a font without '?' (digits only)
  return &font.glyphs[code - font.first];
}

int Canvas::text_width(const Font &font, const char *text, int scale) const {
  int width = 0;
  for (const char *cursor = text; *cursor;)
    width += glyph_(font, cursor)->advance * scale;
  return width;
}

int Canvas::text(int x, int y, const Font &font, const char *text, Rgb color, int scale, Align align) {
  const int width = text_width(font, text, scale);
  if (align == Align::CENTER)
    x -= width / 2;
  else if (align == Align::RIGHT)
    x -= width;
  int pen = x;
  for (const char *cursor = text; *cursor;) {
    const Glyph *g = glyph_(font, cursor);
    const int row_bytes = (g->width + 7) / 8;
    for (int row = 0; row < g->height; row++) {
      const uint8_t *bits = font.bitmap + g->offset + row * row_bytes;
      for (int col = 0; col < g->width; col++) {
        if (!(bits[col / 8] & (0x80 >> (col % 8))))
          continue;
        const int px = pen + (g->x_offset + col) * scale, py = y + (g->y_offset + row) * scale;
        if (scale == 1)
          set(px, py, color);
        else
          fill_rect(px, py, scale, scale, color);
      }
    }
    pen += g->advance * scale;
  }
  return pen - x;
}

}  // namespace zilloscope
