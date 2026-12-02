#include "canvas.h"

#include <algorithm>
#include <cstring>

#include "raster.h"

namespace zilloscope {

namespace {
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
  if (color.r == color.g && color.g == color.b) {
    std::memset(pixels_.data(), color.r, pixels_.size());
    return;
  }
  for (size_t i = 0; i < pixels_.size(); i += 3) {
    pixels_[i] = color.r;
    pixels_[i + 1] = color.g;
    pixels_[i + 2] = color.b;
  }
}

void Canvas::fill_span_(int x0, int x1, int y, Rgb color) {
  uint8_t *p = &pixels_[(size_t(y) * width_ + x0) * 3];
  for (int x = x0; x < x1; x++, p += 3) {
    p[0] = color.r;
    p[1] = color.g;
    p[2] = color.b;
  }
}

void Canvas::fill_rect(int x, int y, int w, int h, Rgb color) {
  const int x0 = std::max(x, 0), x1 = std::min(x + w, int(width_));
  const int y0 = std::max(y, 0), y1 = std::min(y + h, int(height_));
  if (x0 >= x1)
    return;
  for (int j = y0; j < y1; j++)
    fill_span_(x0, x1, j, color);
}

void Canvas::rect(int x, int y, int w, int h, Rgb color) {
  hline(x, y, w, color);
  hline(x, y + h - 1, w, color);
  vline(x, y, h, color);
  vline(x + w - 1, y, h, color);
}

void Canvas::hline(int x, int y, int w, Rgb color) { fill_rect(x, y, w, 1, color); }

void Canvas::vline(int x, int y, int h, Rgb color) { fill_rect(x, y, 1, h, color); }

void Canvas::line(int x0, int y0, int x1, int y1, Rgb color) {
  for_line(x0, y0, x1, y1, [&](int x, int y) { set(x, y, color); });
}

void Canvas::circle(int cx, int cy, int r, Rgb color) {
  for_circle(cx, cy, r, [&](int x, int y) { set(x, y, color); });
}

void Canvas::fill_circle(int cx, int cy, int r, Rgb color) {
  for_disc(cx, cy, r, [&](int x0, int x1, int y) { fill_rect(x0, y, x1 - x0 + 1, 1, color); });
}

namespace {

// The glyph of the character at `cursor`, which moves past it (UTF-8 rules: canvas.h).
const Glyph *glyph(const Font &font, const char *&cursor) {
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

}  // namespace

int text_width(const Font &font, const char *text, int scale) {
  int width = 0;
  for (const char *cursor = text; *cursor;)
    width += glyph(font, cursor)->advance * scale;
  return width;
}

int Canvas::text(int x, int y, const Font &font, const char *text, Rgb color, int scale, Align align) {
  int width = -1;
  if (align != Align::LEFT) {
    width = text_width(font, text, scale);
    x -= align == Align::CENTER ? width / 2 : width;
  }
  int pen = x;
  for (const char *cursor = text; *cursor;) {
    const Glyph *g = glyph(font, cursor);
    const int left = pen + g->x_offset * scale, top = y + g->y_offset * scale;
    pen += g->advance * scale;
    // Only the glyphs that reach the canvas are drawn (a scrolling text is mostly outside it).
    if (left >= width_ || left + g->width * scale <= 0 || top >= height_ || top + g->height * scale <= 0)
      continue;
    const int row_bytes = (g->width + 7) / 8;
    for (int row = 0; row < g->height; row++) {
      const uint8_t *bits = font.bitmap + g->offset + row * row_bytes;
      for (int col = 0; col < g->width; col++) {
        if (!(bits[col / 8] & (0x80 >> (col % 8))))
          continue;
        const int px = left + col * scale, py = top + row * scale;
        if (scale == 1)
          set(px, py, color);
        else
          fill_rect(px, py, scale, scale, color);
      }
    }
  }
  return width >= 0 ? width : pen - x;
}

}  // namespace zilloscope
