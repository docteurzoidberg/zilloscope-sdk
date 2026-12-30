// Native tests of the drawing kit: the text's UTF-8 decoding (Latin-1 letters, French typography, other or truncated
// sequences), its alignments and its clipping at the edges, a font without '?', the generator's reference sequence and
// bounds, the colour helpers, the interpolated sine, the shapes' clipping, the gradient with fewer than two stops, the
// drawings in letters, the pen of pixel art at a size of its own, the option of a tour, the stones painted row by row, the
// frame in floats and its colours.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

#include "../components/zilloscope_fonts/font_hud_5.h"
#include "../components/zilloscope_fonts/font_pixelmix_8.h"
#include "../components/zilloscope_fonts/font_press_start_8.h"
#include "../components/zilloscope_fx/cycles.h"
#include "../components/zilloscope_fx/frame.h"
#include "../components/zilloscope_fx/fx.h"
#include "../components/zilloscope_fx/look.h"
#include "../components/zilloscope_fx/noise.h"
#include "../components/zilloscope_fx/palette.h"
#include "../components/zilloscope_fx/pen.h"
#include "../components/zilloscope_fx/shells.h"
#include "../components/zilloscope_fx/stones.h"
#include "../components/zilloscope_fx/toon.h"
#include "../components/zilloscope_fx/tour.h"
#include "../components/zilloscope_gfx/angle.h"
#include "../components/zilloscope_gfx/canvas.h"
#include "../components/zilloscope_gfx/drawing.h"
#include "../components/zilloscope_gfx/rng.h"
#include "../components/zilloscope_gfx/scroll.h"

using namespace zilloscope;
using zilloscope::fonts::HUD_5;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

// The pixels of a text drawn alone, at (1, 1) on a canvas wide enough.
std::string drawn(const char *text) {
  Canvas canvas(160, 10);
  canvas.text(1, 1, HUD_5, text, Rgb(255, 255, 255));
  return std::string(reinterpret_cast<const char *>(canvas.data()), size_t(canvas.width()) * canvas.height() * 3);
}

void same(const char *text, const char *ascii, const std::string &what) {
  Canvas canvas(1, 1);
  check(text_width(HUD_5, text) == text_width(HUD_5, ascii) && drawn(text) == drawn(ascii),
        "text: " + what);
}

void test_text() {
  same("caf\xC3\xA9 \xC3\x89t\xC3\xA9", "cafe Ete", "Latin-1 letters without their accents");
  same("\xC5\x93uf", "ouf", "oe");
  same("12\xC2\xB0", "12\x7F", "the degree sign in its slot");
  same("a\xC2\xA0" "b", "a b", "no-break space");
  const int space = text_width(HUD_5, " ");
  check(text_width(HUD_5, "prix\xE2\x80\xAF:") == text_width(HUD_5, "prix:") + (space + 1) / 2,
        "text: narrow no-break space (French typography before : ; ! ?, thousands): half a space");
  same("\xC2\xAB oui \xC2\xBB", "\" oui \"", "French quotes");
  same("\xE2\x80\x9C" "a" "\xE2\x80\x9D", "\"a\"", "English quotes");
  same("l\xE2\x80\x99" "eau", "l'eau", "apostrophe");
  same("a\xE2\x80\x93" "b\xE2\x80\x94" "c", "a-b-c", "dashes");
  same("fin\xE2\x80\xA6", "fin.", "ellipsis");
  same("\xE2\x82\xAC" "5", "?5", "another character: '?'");
  same("x\xE2\x80", "x?", "a sequence cut at the text's end: '?', nothing read beyond");
  same("x\xC3", "x?", "a Latin-1 letter cut at the text's end");
}

void test_font_without_question_mark() {
  // A font of the digits only: an unknown character falls back on its first glyph rather than outside its glyphs.
  Font digits = HUD_5;
  digits.first = '0';
  digits.last = '9';
  digits.glyphs = HUD_5.glyphs + ('0' - HUD_5.first);
  Canvas canvas(1, 1);
  check(text_width(digits, "A") == text_width(digits, "0"), "font without '?': its first glyph");
}

void test_rng() {
  // The sequence itself: the device, the simulator and every mirror draw from it, so it must never change
  Rng reference(12345);
  const uint32_t expected[] = {3336926330u, 1697253807u, 2816511904u, 1955480042u, 718842323u};
  bool sequence = true;
  for (uint32_t value : expected)
    sequence = sequence && reference.next() == value;
  check(sequence, "rng: the reference sequence of xorshift32");
  Rng zero(0), one(1);
  check(zero.next() == one.next(), "rng: a zero seed is taken as 1");
  Rng rng(12345);
  bool inside = true;
  for (int i = 0; i < 10000; i++) {
    const int32_t v = rng.range(-3, 3);
    inside = inside && v >= -3 && v <= 3;
  }
  check(inside, "rng: range(-3, 3) within its bounds");
  const int32_t min = std::numeric_limits<int32_t>::min(), max = std::numeric_limits<int32_t>::max();
  check(rng.range(min, max) == min, "rng: the full range, without overflow");
  check(rng.range(max - 1, max) >= max - 1, "rng: a range at the top");
  // rangef stays below its high bound, even for the draws that round to 1 in float.
  bool below = true;
  Rng top(1);
  for (int i = 0; i < 200000; i++)
    below = below && fx::rangef(top, 0.0f, 3.0f) < 3.0f;
  check(below, "rangef: below its high bound");
}

// Pixels lit (not black) in a canvas.
int lit(const Canvas &canvas) {
  int count = 0;
  for (size_t i = 0; i < size_t(canvas.width()) * canvas.height(); i++) {
    const uint8_t *p = canvas.data() + i * 3;
    count += (p[0] | p[1] | p[2]) != 0;
  }
  return count;
}

std::string pixels(const Canvas &canvas) {
  return std::string(reinterpret_cast<const char *>(canvas.data()), size_t(canvas.width()) * canvas.height() * 3);
}

// CENTER and RIGHT shift the text by half its width and by its width; each returns the width.
void test_alignment() {
  const char *text = "Zillo 21";
  const int width = text_width(HUD_5, text);
  Canvas left(80, 8), center(80, 8), right(80, 8);
  const int a = left.text(10, 1, HUD_5, text, Rgb(255, 255, 255));
  const int b = center.text(10 + width / 2, 1, HUD_5, text, Rgb(255, 255, 255), 1, Align::CENTER);
  const int c = right.text(10 + width, 1, HUD_5, text, Rgb(255, 255, 255), 1, Align::RIGHT);
  check(a == width && b == width && c == width, "align: each returns the width");
  check(lit(left) > 0 && pixels(left) == pixels(center) && pixels(left) == pixels(right),
        "align: the same pixels, moved by half the width and by the width");
  Canvas big(80, 16);
  check(big.text(0, 0, HUD_5, text, Rgb(9, 9, 9), 2) == text_width(HUD_5, text, 2) &&
            text_width(HUD_5, text, 2) == 2 * width,
        "align: a scale doubles the width");
}

// Text and shapes cut at the edges: what falls inside is what a larger canvas would show there.
void test_clipping() {
  const char *text = "AB8";
  Canvas cut(12, 7), whole(16, 7);
  cut.text(-4, 1, HUD_5, text, Rgb(200, 100, 50));
  whole.text(0, 1, HUD_5, text, Rgb(200, 100, 50));
  bool same_columns = true;
  for (int y = 0; y < 7; y++)
    for (int x = 0; x < 12; x++)
      same_columns = same_columns && cut.get(x, y) == whole.get(x + 4, y);
  check(lit(cut) > 0 && same_columns, "clip: a text cut on the left");
  Canvas below(12, 3);
  below.text(0, 0, HUD_5, text, Rgb(255, 0, 0));  // the glyphs start below y: 3 rows show part of them
  check(lit(below) > 0 && lit(below) < lit(whole), "clip: a text cut at the bottom");

  Canvas c(10, 6);
  c.fill_rect(-5, -5, 8, 7, Rgb(1, 2, 3));
  check(lit(c) == 3 * 2 && c.get(2, 1) == Rgb(1, 2, 3) && c.get(3, 0) == Rgb(), "clip: a rectangle over the corner");
  c.clear();
  c.fill_rect(10, 0, 5, 5, Rgb(255, 255, 255));
  c.fill_rect(0, -9, 5, 5, Rgb(255, 255, 255));
  c.set(-1, 0, Rgb(255, 255, 255));
  c.set(0, 6, Rgb(255, 255, 255));
  check(lit(c) == 0, "clip: outside, nothing drawn");
  c.line(-20, 3, 30, 3, Rgb(0, 255, 0));
  check(lit(c) == 10, "clip: a line across, its 10 pixels inside");
  c.clear();
  c.fill_circle(0, 0, 3, Rgb(0, 0, 255));
  check(lit(c) > 0 && c.get(0, 0) == Rgb(0, 0, 255) && c.get(5, 5) == Rgb(), "clip: a disc on the corner");
  c.clear(Rgb(7, 8, 9));
  check(c.get(9, 5) == Rgb(7, 8, 9) && c.get(0, 0) == Rgb(7, 8, 9), "clear: a colour everywhere");

  // A canvas copied into another (Canvas::blit): in place, and cut off at the edges
  Canvas small(3, 2);
  small.clear(Rgb(10, 20, 30));
  small.set(2, 1, Rgb(40, 50, 60));
  Canvas big(6, 4);
  big.blit(small, 2, 1);
  check(lit(big) == 6 && big.get(2, 1) == Rgb(10, 20, 30) && big.get(4, 2) == Rgb(40, 50, 60) && big.get(1, 1) == Rgb(),
        "blit: in place");
  big.clear();
  big.blit(small, -2, 3);
  check(lit(big) == 1 && big.get(0, 3) == Rgb(10, 20, 30), "blit: cut off at the left and the bottom");
  big.clear();
  big.blit(small, 6, 0);
  check(lit(big) == 0, "blit: outside, nothing copied");
}

void test_colors() {
  check(hsv(0, 255, 255) == Rgb(255, 0, 0), "hsv: red");
  check(hsv(123, 0, 77) == Rgb(77, 77, 77), "hsv: no saturation, grey");
  check(hsv(200, 255, 0) == Rgb(0, 0, 0), "hsv: no value, black");
  const Rgb green = hsv(85, 255, 255), blue = hsv(171, 255, 255);
  check(green.g == 255 && green.r < 8 && green.b == 0, "hsv: a third of the way, green");
  check(blue.b == 255 && blue.g < 8 && blue.r == 0, "hsv: two thirds, blue");
  check(scale(Rgb(200, 100, 255), 255) == Rgb(200, 100, 255) && scale(Rgb(200, 100, 255), 0) == Rgb() &&
            scale(Rgb(200, 100, 255), 128) == Rgb(100, 50, 128),
        "scale: whole, none, half");
  const Rgb a(0, 100, 255), b(255, 200, 0);
  check(mix(a, b, 0) == a && mix(a, b, 255) == b && mix(a, b, 128) == Rgb(128, 150, 127), "mix: ends and middle");
}

// The interpolated sine: its quarters, its wrapping, close to std::sin, and a long time phase stays exact.
void test_sin_phase() {
  const uint32_t period = 9425;
  // fx::min / fx::max: integers of two types (uint32_t is unsigned long on the ESP32)
  static_assert(fx::min(uint32_t(9000), 7000u) == 7000u && fx::max(uint32_t(3), 1u) == 3u, "fx::min, fx::max");
  static_assert(fx::min(uint64_t(1) << 40, 7000u) == 7000u && fx::max(-3, int64_t(-5)) == -3, "fx::min, fx::max");
  static_assert(std::is_same_v<decltype(fx::min(uint8_t(1), uint64_t(2))), uint64_t>, "fx::min: the wider type");
  check(fx::min(5ul, 6u) == 5u && fx::max(5ul, 6u) == 6u, "fx::min, fx::max: unsigned long");
  check(fx::sin_phase(0, period) == 0.0f && fx::cos_phase(0, period) == 1.0f, "sin_phase: at 0");
  check(std::fabs(fx::sin_phase(period / 4, period) - 1.0f) < 1e-3f &&
            std::fabs(fx::sin_phase(3 * period / 4, period) + 1.0f) < 1e-3f,
        "sin_phase: a quarter and three quarters");
  check(fx::sin_phase(period + 1234, period) == fx::sin_phase(1234, period), "sin_phase: modulo the period");
  float worst = 0;
  for (uint32_t phase = 0; phase < period; phase += 7) {
    const double angle = 2 * 3.14159265358979 * phase / period;
    worst = std::fmax(worst, std::fabs(fx::sin_phase(phase, period) - float(std::sin(angle))));
    worst = std::fmax(worst, std::fabs(fx::cos_phase(phase, period) - float(std::cos(angle))));
  }
  check(worst < 1e-4f, "sin_phase: within 1e-4 of std::sin, " + std::to_string(worst));
  const uint32_t late = 4000000000u - 4000000000u % period;  // 46 days of milliseconds, a whole number of periods
  check(fx::sin_phase(late + 2000, period) == fx::sin_phase(2000, period), "sin_phase: exact after 46 days");
}

void test_gradient() {
  const std::vector<uint8_t> one = fx::gradient({{0.0f, 10, 20, 30}}, 4);
  check(one.size() == 12 && one[9] == 10 && one[10] == 20 && one[11] == 30, "gradient: one stop, its colour");
  const std::vector<uint8_t> none = fx::gradient({}, 3);
  check(none.size() == 9 && none[0] == 0 && none[8] == 0, "gradient: no stop, black");
  const std::vector<uint8_t> two = fx::gradient({{0.0f, 0, 0, 0}, {1.0f, 200, 100, 50}}, 3);
  check(two[0] == 0 && two[6] == 200 && two[7] == 100 && two[8] == 50, "gradient: its two ends");
}

// draw_glyph: unclipped, the pixels Canvas::text draws (a scale too); clipped, only the rows of its window.
void test_draw_glyph() {
  for (int scale = 1; scale <= 2; scale++) {
    Canvas by_text(20, 20), by_glyph(20, 20);
    by_text.text(3, 2, HUD_5, "8", Rgb(255, 0, 0), scale);
    draw_glyph(by_glyph, HUD_5, '8', 3, 2, Rgb(255, 0, 0), scale, -1000, 1000);
    check(std::memcmp(by_text.data(), by_glyph.data(), 20 * 20 * 3) == 0,
          "draw_glyph: the pixels of Canvas::text, scale " + std::to_string(scale));
  }
  Canvas whole(20, 20), clipped(20, 20);
  draw_glyph(whole, HUD_5, '8', 3, 2, Rgb(0, 255, 0), 1, -1000, 1000);
  draw_glyph(clipped, HUD_5, '8', 3, 2, Rgb(0, 255, 0), 1, 4, 6);
  bool rows_ok = true;
  for (int y = 0; y < 20; y++)
    for (int x = 0; x < 20; x++)
      rows_ok = rows_ok && clipped.get(x, y) == (y >= 4 && y < 6 ? whole.get(x, y) : Rgb());
  check(rows_ok, "draw_glyph: only the rows of its window");
}

}  // namespace

// The pen with the coordinates of an animation in floats: what falls outside is not drawn, a coordinate that is not a
// number nor finite included (an effect's division by zero); -0.5 is outside, as in the lab. Then its shapes, its
// 5 x 7 text and a drawing stretched.
void test_fx_bounds() {
  zilloscope::Canvas canvas(35, 25);
  zilloscope::fx::Pen<35, 25> fb(canvas.data());
  const float bad[] = {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                       -std::numeric_limits<float>::infinity()};
  for (float v : bad) {
    fb.set(v, 3, 255, 0, 0);
    fb.set(3, v, 255, 0, 0);
    fb.add(v, v, 255, 0, 0);
    fb.max(v, 3, 255, 0, 0);
  }
  fb.set(-0.5f, 0, 255, 0, 0);
  fb.set(35, 0, 255, 0, 0);
  bool dark = true;
  for (int i = 0; i < 35 * 25 * 3; i++)
    dark = dark && canvas.data()[i] == 0;
  check(dark, "fx bounds: nothing drawn for NaN, infinities, -0.5 and the width");
  fb.set(34.9f, 24.9f, 255, 0, 0);
  check(canvas.data()[(24 * 35 + 34) * 3] == 255, "fx bounds: the last pixel, truncated");

  const auto lit = [&] {
    int count = 0;
    for (int y = 0; y < 25; y++)
      for (int x = 0; x < 35; x++)
        count += !(canvas.get(x, y) == Rgb());
    return count;
  };
  fb.fill(0);
  fb.set(2, 2, 300, -5, 128);
  fb.add(2, 2, -100, 40, 200);
  fb.max(2, 2, 10, 90, 0);
  check(canvas.get(2, 2) == Rgb(155, 90, 255), "pen in floats: channels bounded, add in both ways, max by channel");
  fb.fill(0);
  fb.fill_rect(-3.5f, 22.9f, 6.2f, 9, 1, 2, 3);
  check(lit() == 3 * 3 && canvas.get(0, 22) == Rgb(1, 2, 3) && canvas.get(2, 24) == Rgb(1, 2, 3),
        "pen in floats: a rectangle cut toward zero, then at the edges");
  fb.fill(0);
  fb.line(1.4f, 1.6f, 6.4f, 1.6f, 9, 9, 9, fx::Blend::SET);
  fb.line(-600, 10, 600, 10, 5, 5, 5, fx::Blend::ADD);
  check(canvas.get(1, 2) == Rgb(9, 9, 9) && canvas.get(6, 2) == Rgb(9, 9, 9) && canvas.get(7, 2) == Rgb() &&
            canvas.get(0, 10) == Rgb() && lit() == 6,
        "pen in floats: a line between its rounded ends; one that stops after 512 pixels");
  fb.fill(0);
  fb.circle(10, 10, 3, 4, 4, 4, fx::Blend::SET);
  const int ring = lit();
  fb.fill_circle(10, 10, 3, 4, 4, 4, fx::Blend::MAX);
  check(ring == 16 && lit() > ring && canvas.get(10, 10) == Rgb(4, 4, 4) && canvas.get(13, 10) == Rgb(4, 4, 4) &&
            canvas.get(14, 10) == Rgb(),
        "pen in floats: a circle and its disc");
  fb.fill(0);
  const int after = fb.text(1.4f, 2, "I1", 7, 8, 9), after_big = fb.text(30, 20, "W", 1, 1, 1, 2);
  check(after == 13 && after_big == 42 && canvas.get(2, 2) == Rgb(7, 8, 9) && canvas.get(1, 2) == Rgb() &&
            fx::text_width("I1") == 11 && fx::glyph_index('i') == fx::glyph_index('I') && fx::glyph_index('~') == -1,
        "pen in floats: the 5 x 7 text, its advance, lower case as upper case");
  static constexpr const char *const kDotRows[] = {
      "A.",
      ".B",
  };
  static constexpr Ink kDotInks[] = {{'A', Rgb(10, 0, 0)}, {'B', Rgb(0, 20, 0)}};
  DRAWING_CHECK(kDotRows, kDotInks);
  fb.fill(0);
  fb.draw_scaled(drawing(kDotRows), 33, 23, 4, 4, make_inks(kDotInks));
  fb.draw_scaled(drawing(kDotRows), 4, 4, 4, 2, make_inks(kDotInks), true);
  check(canvas.get(33, 23) == Rgb(10, 0, 0) && canvas.get(34, 24) == Rgb(10, 0, 0) && canvas.get(6, 4) == Rgb(10, 0, 0) &&
            canvas.get(7, 4) == Rgb(10, 0, 0) && canvas.get(4, 5) == Rgb(0, 20, 0) && canvas.get(4, 4) == Rgb() &&
            lit() == 4 + 4,
        "pen: a drawing stretched, cut at the corner, and in a mirror");
}

// The integer angles (angle.h): the same on every platform, so plain values.
void test_angles() {
  check(sin_q14(30) == 8192 && cos_q14(60) == 8192 && sin_q14(-90) == -16384 && sin_q14(450) == 16384,
        "angle: the sine table");
  check(sin_q14_fine(30 * 16) == 8192 && sin_q14_fine(30 * 16 + 8) == (8192 + 8438 + 1) / 2,
        "angle: between the table's degrees");
  check(bearing_deg(0, 5) == 0 && bearing_deg(5, 0) == 90 && bearing_deg(0, -5) == 180 && bearing_deg(-5, 0) == 270,
        "angle: the four axes");
  check(bearing_deg(3, 3) == 45 && bearing_deg(3, -3) == 135 && bearing_deg(-3, -3) == 225 &&
            bearing_deg(-3, 3) == 315 && bearing_deg(0, 0) == 0,
        "angle: the diagonals, the null vector");
  // The floor: 1732 / 1000 is just under tan 60, so 59.999 degrees past south is 239.
  check(bearing_deg(1000, 1732) == 30 && bearing_deg(-1732, -1000) == 239, "angle: 30 degrees, and the floor");
}

// A text longer than its column (scroll.h): held, then scrolled in a loop. Drawn as the projects' views drew it before
// it moved to the kit (Megazillo's media view: the text whole, a second copy, then what spills out of the column
// cleared), at every step of a whole cycle, for a few texts, fonts and columns.
void test_scrolled_text() {
  const Scroll scroll{30, 1500, 20};
  const int width = 60;
  check(scroll_shift(100, 0, scroll) == 0 && scroll_shift(100, 1499, scroll) == 0 &&
            scroll_shift(100, 1500, scroll) == 0 && scroll_shift(100, 2500, scroll) == 30,
        "scroll: held at its start, then 30 pixels a second");
  // The cycle: the hold, then the text and its gap travelled (120 px at 30 px/s: 4 s)
  check(scroll_shift(100, 5499, scroll) == 119 && scroll_shift(100, 5500, scroll) == 0 &&
            scroll_shift(100, 7000, scroll) == 0,
        "scroll: the cycle starts again: " + std::to_string(scroll_shift(100, 5499, scroll)));
  const char *texts[] = {"AB", "AIR FRANCE KLM", "THE LONGEST AIRLINE NAME OF THE WORLD", "WIZZ AIR MALTA"};
  const Font *fonts[] = {&fonts::PIXELMIX_8, &fonts::PRESS_START_8};
  const Scroll scrolls[] = {{30, 1500, 20}, {20, 1500, 12}};
  ScrolledText scrolled;
  int frames = 0, different = 0;
  for (const char *text : texts)
    for (const Font *font : fonts)
      for (const Scroll &s : scrolls)
        for (int column : {width, 35, 20}) {
          const int text_w = text_width(*font, text);
          const int travel = text_w + s.gap;
          const uint64_t cycle = s.hold_ms + uint64_t(travel) * 1000 / uint64_t(s.pixels_per_second);
          for (uint64_t since = 0; since < cycle + 200; since += 33) {
            Canvas expected(96, 24), got(96, 24);
            const int x = 10, y = 7;
            // Before: whole, then the spill cleared
            const int shift = text_w <= column ? 0 : scroll_shift(text_w, since, s);
            expected.text(x - shift, y, *font, text, Rgb(255, 176, 0));
            if (text_w > column && travel - shift < column)
              expected.text(x - shift + travel, y, *font, text, Rgb(255, 176, 0));
            expected.fill_rect(0, 0, x, 24, Rgb());
            expected.fill_rect(x + column, 0, 96 - x - column, 24, Rgb());
            scrolled.draw(got, x, y, column, 10, *font, text, Rgb(255, 176, 0), Rgb(), since, s);
            frames++;
            if (std::memcmp(expected.data(), got.data(), size_t(96) * 24 * 3) != 0)
              different++;
          }
        }
  check(different == 0, "scroll: the same pixels as before, " + std::to_string(different) + " of " +
                            std::to_string(frames) + " frames different");
  // Columns of other sizes in turn (a view's lines), the strip kept: the same pixels
  Canvas wide(96, 24), narrow(96, 24);
  scrolled.draw(wide, 10, 7, 60, 10, fonts::PIXELMIX_8, "THE LONGEST AIRLINE NAME", Rgb(255, 255, 255), Rgb(), 3000,
                scroll);
  scrolled.draw(narrow, 10, 7, 20, 8, fonts::PIXELMIX_8, "THE LONGEST AIRLINE NAME", Rgb(255, 255, 255), Rgb(), 3000,
                scroll);
  bool cut = true;
  for (int y = 0; y < 24; y++)
    for (int x = 0; x < 96; x++)
      cut = cut && (narrow.get(x, y) == ((x >= 10 && x < 30 && y >= 7 && y < 15) ? wide.get(x, y) : Rgb()));
  check(cut, "scroll: a narrower column after a wider one, its part of the strip only");
  // On a background of its own: the column's strip only, nothing outside it
  Canvas canvas(96, 24);
  canvas.clear(Rgb(0, 0, 255));
  scrolled.draw(canvas, 10, 7, 20, 9, fonts::PIXELMIX_8, "A LONG TEXT", Rgb(255, 255, 255), Rgb(20, 20, 20), 0, scroll);
  check(canvas.get(9, 7) == Rgb(0, 0, 255) && canvas.get(30, 7) == Rgb(0, 0, 255) &&
            canvas.get(10, 16) == Rgb(0, 0, 255) && canvas.get(29, 15) == Rgb(20, 20, 20),
        "scroll: its strip on its background, in its column only");
}

// The effects' time and colour helpers of the kit (fx.h), at their bounds.
void test_fx_helpers() {
  check(fx::turn(0, 1000) == 0 && fx::turn(999, 1000) == 255 && fx::turn(1000, 1000) == 0 && fx::turn(250, 1000) == 64,
        "fx: turn, a quarter turn and the period's ends");
  check(fx::turn(uint64_t(1) << 40, 3000) == int(((uint64_t(1) << 40) % 3000) * 256 / 3000), "fx: turn for days");
  check(fx::wrapf(-1.0f, 10.0f) == 9.0f && fx::wrapf(10.0f, 10.0f) == 0.0f && fx::wrapf(3.5f, 10.0f) == 3.5f,
        "fx: wrapf below, at and within the loop");
  check(fx::units(0.0f) == 0 && fx::units(3.14159265f) == 128, "fx: units, half a turn");
  check(fx::cowave(0) == 1.0f && fx::cowave(-64) == 0.0f && fx::cowave(10.25f) == fx::wave(74.25f), "fx: cowave, the cosine");
  check(fx::clamp01(-0.5f) == 0.0f && fx::clamp01(0.25f) == 0.25f && fx::clamp01(7.0f) == 1.0f, "fx: clamp01");
  check(fx::lerp(10, 20, 0) == 10.0f && fx::lerp(10, 20, 0.25f) == 12.5f && fx::lerp(10, 20, 2) == 30.0f, "fx: lerp, and beyond");
  Rng rng(11);
  bool same = fx::sqrt(0.0f) == 0.0f && fx::sqrt(144.0f) == 12.0f && fx::divide(1, 4) == 0.25f;
  for (int i = 0; i < 20000; i++) {
    const float a = fx::rangef(rng, 0, 5000);
    const float b = fx::rangef(rng, -90, 90);
    same &= fx::sqrt(a) == std::sqrt(a) && (b == 0 || fx::divide(a, b) == a / b);
  }
  check(same, "fx: sqrt and divide, the floats of std::sqrt and of the division");
  const fx::Pace normal(Params{}), slow(Params{{"speed", "0.25"}}), none(Params{{"speed", "0"}}),
      weather(Params{}, "speed", 2.0f), fast(Params{{"speed", "4"}});
  const uint64_t days35 = uint64_t(35) * 24 * 3600 * 1000;
  check(normal.at(1234) == 1234 && slow.at(1000) == 250 && none.thousandths() == 1 && none.at(5000) == 5 &&
            weather.at(33) == 66 && fast.at(days35) == days35 * 4,
        "fx: Pace, the speed option in thousandths (at least 1), the time at that speed for weeks");
  check(fx::channel(-3.0f) == 0 && fx::channel(254.5f) == 255 && fx::channel(300.0f) == 255 && fx::channel(12.4f) == 12,
        "fx: channel, rounded once and bounded");
}

// A drawing in letters (drawing.h): its size read from its rows, the colours of its letters, a variant of them, and what
// DRAWING_CHECK asks at build time, from any namespace.
constexpr const char *const kBoat[] = {
    ".S.",
    "SSS",
    "HHH",
};
constexpr Ink kBoatInks[] = {{'S', Rgb(250, 250, 250)}, {'H', Rgb(120, 60, 20)}};
DRAWING_CHECK(kBoat, kBoatInks);
namespace elsewhere {
DRAWING_CHECK(kBoat, kBoatInks);
}  // namespace elsewhere
constexpr const char *const kUneven[] = {"SS", "S"};
constexpr Ink kHullOnly[] = {{'H', Rgb(1, 2, 3)}};
static_assert(!rows_even(kUneven), "drawing: rows of different lengths are refused");
static_assert(!rows_inked(kBoat, kHullOnly), "drawing: a letter without a colour is refused");
static_assert(rows_inked(kUneven, kBoatInks) && row_length("") == 0 && row_length(kBoat[0]) == 3,
              "drawing: the letters of a table, the length of a row");

void test_drawing() {
  constexpr Drawing boat = drawing(kBoat);
  static_assert(boat.w == 3 && boat.h == 3, "drawing: its size is that of its rows");
  constexpr Inks inks = make_inks(kBoatInks);
  constexpr Ink kRedSail[] = {{'S', Rgb(200, 0, 0)}};
  constexpr Inks red = change_inks(inks, kRedSail);
  check(boat.rows == kBoat && boat.rows[0][1] == 'S' && boat.rows[0][0] == '.', "drawing: its rows, as written");
  check(inks.of[uint8_t('S')] == Rgb(250, 250, 250) && inks.of[uint8_t('H')] == Rgb(120, 60, 20) &&
            inks.of[uint8_t('.')] == Rgb() && inks.of[uint8_t('Z')] == Rgb(),
        "drawing: each letter its colour, black for the others");
  check(red.of[uint8_t('S')] == Rgb(200, 0, 0) && red.of[uint8_t('H')] == inks.of[uint8_t('H')] &&
            inks.of[uint8_t('S')] == Rgb(250, 250, 250),
        "drawing: a variant changes its letters only, and leaves the first table as it was");
}

// The pen of pixel art (fx/pen.h), at a size that is no display's: what it draws, and that nothing goes past the edges.
void test_pen() {
  using SmallPen = fx::Pen<12, 6>;
  static_assert(SmallPen::kWidth == 12 && SmallPen::kHeight == 6, "pen: its size is the template's");
  constexpr int kGuard = 12 * 3;  // a row before and after the picture, to see what would be written outside
  uint8_t buffer[12 * 6 * 3 + 2 * kGuard];
  const auto clear = [&] { std::memset(buffer, 0, sizeof(buffer)); };
  const auto untouched = [&] {
    for (int i = 0; i < kGuard; i++)
      if (buffer[i] || buffer[sizeof(buffer) - 1 - i])
        return false;
    return true;
  };
  SmallPen pen(buffer + kGuard);
  const auto at = [&](int x, int y) {
    const uint8_t *q = pen.row(y) + x * 3;
    return Rgb(q[0], q[1], q[2]);
  };
  const auto lit = [&] {
    int count = 0;
    for (int y = 0; y < 6; y++)
      for (int x = 0; x < 12; x++)
        count += !(at(x, y) == Rgb());
    return count;
  };

  clear();
  pen.put(0, 0, Rgb(1, 2, 3));
  pen.put(11, 5, Rgb(4, 5, 6));
  for (const int x : {-1, 12})
    for (const int y : {-1, 0, 5, 6})
      pen.put(x, y, Rgb(9, 9, 9));
  pen.put(3, -1, Rgb(9, 9, 9));
  pen.put(3, 6, Rgb(9, 9, 9));
  check(lit() == 2 && at(0, 0) == Rgb(1, 2, 3) && at(11, 5) == Rgb(4, 5, 6) && pen.at(12, 0) == nullptr && untouched(),
        "pen: put, the corners and nothing outside");

  clear();
  pen.put(2, 2, Rgb(200, 100, 0));
  pen.add(2, 2, Rgb(100, 100, 100));
  pen.add(3, 2, Rgb(100, 200, 50), 128);
  pen.mix(2, 2, Rgb(0, 0, 0), 128);
  pen.mix(40, 2, Rgb(255, 255, 255), 128);
  check(at(2, 2) == Rgb(127, 100, 50) && at(3, 2) == Rgb(50, 100, 25) && lit() == 2,
        "pen: add stops at 255, in 256ths; mix goes part of the way");

  uint8_t pixel[3] = {10, 200, 30};
  SmallPen::brighten(pixel, Rgb(100, 100, 100), 128);
  check(pixel[0] == 50 && pixel[1] == 200 && pixel[2] == 50, "pen: brighten keeps the brighter of each channel");

  clear();
  pen.span(-5, 40, 1, Rgb(7, 7, 7));
  pen.span(2, 3, 9, Rgb(7, 7, 7));
  pen.rect(10, 4, 5, 5, Rgb(8, 8, 8));
  check(lit() == 12 + 4 && at(0, 1) == Rgb(7, 7, 7) && at(11, 1) == Rgb(7, 7, 7) && at(10, 4) == Rgb(8, 8, 8) &&
            at(11, 5) == Rgb(8, 8, 8) && untouched(),
        "pen: a span and a rectangle cut at the edges");

  clear();
  pen.rect(0, 0, 12, 6, Rgb(200, 100, 50));
  pen.veil(-2, -2, 4, 4, Rgb(0, 0, 0), 128);
  check(at(0, 0) == Rgb(100, 50, 25) && at(1, 1) == Rgb(100, 50, 25) && at(2, 1) == Rgb(200, 100, 50) &&
            at(1, 2) == Rgb(200, 100, 50) && untouched(),
        "pen: a veil over a corner, on what it covers only");

  clear();
  pen.disc(5.0f, 2.0f, 2.0f, Rgb(1, 1, 1));
  check(lit() == 13 && at(5, 0) == Rgb(1, 1, 1) && at(3, 2) == Rgb(1, 1, 1) && at(7, 2) == Rgb(1, 1, 1) &&
            at(4, 0) == Rgb() && at(3, 1) == Rgb(),
        "pen: a disc, the pixels within its radius: " + std::to_string(lit()));
  clear();
  pen.disc(0.0f, 0.0f, 50.0f, Rgb(1, 1, 1));
  pen.disc(3.0f, 3.0f, 0.0f, Rgb(2, 2, 2));
  pen.disc(3.0f, 3.0f, std::numeric_limits<float>::quiet_NaN(), Rgb(2, 2, 2));
  check(lit() == 72 && at(3, 3) == Rgb(1, 1, 1) && untouched(), "pen: a disc larger than the display; none of no radius");

  clear();
  pen.glow(5.0f, 2.0f, 4.0f, Rgb(200, 100, 0), 1.0f);
  check(at(5, 2) == Rgb(200, 100, 0) && at(4, 2).r < 200 && at(4, 2).r > at(3, 2).r && at(3, 2).r > at(2, 2).r &&
            at(4, 2) == at(6, 2) && at(5, 1) == at(5, 3) && at(9, 2) == Rgb() && at(5, 2).b == 0 && untouched(),
        "pen: a glow, the colour at its middle, less and less to its radius, the same on both sides");
  pen.glow(5.0f, 2.0f, 4.0f, -300, -300, -300);
  check(at(5, 2) == Rgb(), "pen: a negative glow takes light away, down to black");
  clear();
  pen.glow(-2.0f, 7.0f, 6.0f, Rgb(255, 255, 255), 1.0f);
  pen.ring(11.0f, 0.0f, 3.0f, 1.0f, Rgb(255, 255, 255), 1.0f);
  check(lit() > 0 && at(11, 3).r > 0 && at(11, 0) == Rgb() && untouched(),
        "pen: a glow and a ring across the corners, the ring dark in its middle");

  // Drawings in letters
  static constexpr const char *const kFlagRows[] = {
      "AB.",
      "A..",
  };
  static constexpr Ink kFlagInks[] = {{'A', Rgb(10, 0, 0)}, {'B', Rgb(0, 20, 0)}};
  DRAWING_CHECK(kFlagRows, kFlagInks);
  static constexpr Drawing kFlag = drawing(kFlagRows);
  static constexpr Inks kInks = make_inks(kFlagInks);
  clear();
  pen.draw(kFlag, 1, 1, kInks);
  pen.draw(kFlag, 6, 1, kInks, true);
  check(lit() == 6 && at(1, 1) == Rgb(10, 0, 0) && at(2, 1) == Rgb(0, 20, 0) && at(3, 1) == Rgb() &&
            at(1, 2) == Rgb(10, 0, 0) && at(6, 1) == Rgb() && at(7, 1) == Rgb(0, 20, 0) && at(8, 1) == Rgb(10, 0, 0) &&
            at(8, 2) == Rgb(10, 0, 0),
        "pen: a drawing in its inks, and in a mirror");
  clear();
  pen.draw(kFlag, -1, 5, kInks);
  pen.draw(kFlag, 11, -1, kInks, true);
  pen.draw(kFlag, 30, 30, kInks);
  check(lit() == 1 && at(0, 5) == Rgb(0, 20, 0) && untouched(), "pen: a drawing cut at the edges, or outside");
  clear();
  int letters = 0;
  pen.letters(kFlag, 4, 2, true, [&](uint8_t *q, uint8_t key, int x, int y) {
    letters++;
    SmallPen::write(q, Rgb(key, uint8_t(x), uint8_t(y)));
  });
  check(letters == 3 && at(4, 2) == Rgb('A', 4, 2) && at(4, 3) == Rgb('A', 4, 3) && at(5, 3) == Rgb('B', 5, 3),
        "pen: each letter of a drawing upside down, with where it is");

  // 3 x 5 letters
  clear();
  pen.text("1", 0, 0, Rgb(5, 5, 5));
  check(lit() == 8 && at(1, 0) == Rgb(5, 5, 5) && at(0, 1) == Rgb(5, 5, 5) && at(0, 4) == Rgb(5, 5, 5) &&
            at(2, 4) == Rgb(5, 5, 5) && at(0, 0) == Rgb() && at(3, 0) == Rgb(),
        "pen: a digit of 3 x 5: " + std::to_string(lit()));
  check(SmallPen::text_width("AB") == 7 && SmallPen::text_width("AB", 2) == 14 && SmallPen::centred("A") == 4 &&
            SmallPen::centred("AB", 2) == -1 && fx::pen::letter('a') == 0 && fx::pen::letter('A') != 0,
        "pen: the width of a text, its column in the middle, a blank for what has no letter");
  clear();
  pen.text("11", 0, 0, Rgb(5, 5, 5), 1, 1, 256);
  const int one = lit();
  pen.text("11", 0, 0, Rgb(200, 200, 200), 1, 2, 128);
  check(one == 8 && lit() == 16 && at(1, 0) == Rgb(102, 102, 102) && at(5, 0) == Rgb(100, 100, 100),
        "pen: the first letters of a text only, and part of the way over what is there");
  pen.text("11", 0, 0, Rgb(9, 9, 9), 1, 2, 0);
  check(at(5, 0) == Rgb(100, 100, 100), "pen: a text of no weight leaves the picture");
  clear();
  pen.outlined("1", 4, 0, Rgb(50, 50, 50), Rgb(1, 1, 1));
  check(at(5, 0) == Rgb(50, 50, 50) && at(4, 0) == Rgb(1, 1, 1) && at(6, 0) == Rgb(1, 1, 1) && at(3, 1) == Rgb(1, 1, 1) &&
            at(7, 5) == Rgb(1, 1, 1) && at(3, 0) == Rgb() && untouched(),
        "pen: a text with its edge, around it and at its bottom right");
  clear();
  pen.text("88888", -6, -2, Rgb(3, 3, 3), 2);
  check(lit() > 0 && untouched(), "pen: a text larger than the display");

  // Whole numbers of a float, without a branch
  check(fx::pen::floor(-0.5f) == -1 && fx::pen::floor(2.0f) == 2 && fx::pen::ceil(-0.5f) == 0 && fx::pen::ceil(2.1f) == 3 &&
            fx::pen::round(2.5f) == 3 && fx::pen::round(-2.5f) == -2 && fx::pen::byte(-4) == 0 && fx::pen::byte(300) == 255,
        "pen: floor, ceil and round of a float, a byte bounded");
  check(fx::pen::scaled(Rgb(100, 200, 50), 1.5f) == Rgb(150, 255, 75) &&
            fx::pen::mixed(Rgb(0, 100, 200), Rgb(100, 0, 200), 0.25f) == Rgb(25, 75, 200),
        "pen: a colour scaled, bounded, and two mixed");
}

// The maths and the colours that the effects of several projects share (fx.h, cycles.h): the quick arctangent, the
// way there and back, the bounded smooth step, e^-x, the hue in floats, the colours in a word, the hash of a place.
void test_fx_shared() {
  check(fx::turn_of(1, 0) == 0 && fx::turn_of(0, 1) == 64 && fx::turn_of(-1, 0) == 128 && fx::turn_of(0, -1) == 192 &&
            fx::turn_of(0, 0) == 0 && fx::turn_of(3, 3) > 31.7f && fx::turn_of(3, 3) < 32.3f,
        "turn_of: the axes, the diagonal, the null vector");
  float worst = 0;
  for (int a = 0; a < 3600; a++) {
    const float angle = float(a) * 0.1f * 3.14159265f / 180, x = std::cos(angle) * 40, y = std::sin(angle) * 40;
    const float turn = fx::turn_of(x, y);
    float off = std::fabs(turn - float(a) * 256 / 3600);
    off = std::min(off, 256 - off);
    worst = std::max(worst, off);
    if (!(turn >= 0 && turn <= 256))
      worst = 1000;
  }
  check(worst < 0.27f, "turn_of: within a quarter of a table step all the way round: " + std::to_string(worst));

  check(fx::angle_of(1, 0) == 0 && fx::angle_of(0, 1) == 64 && fx::angle_of(-1, 0) == 128 && fx::angle_of(0, -1) == -64 &&
            fx::angle_of(0, 0) == 0 && fx::angle_of(5, -5) < -31.99f && fx::angle_of(5, -5) > -32.01f,
        "angle_of: the axes, a diagonal below, the null vector");
  float finest = 0;
  for (int a = -1799; a < 1800; a++) {
    const float angle = float(a) * 0.1f * 3.14159265f / 180, x = std::cos(angle) * 40, y = std::sin(angle) * 40;
    finest = std::max(finest, std::fabs(fx::angle_of(x, y) - float(a) * 256 / 3600));
  }
  check(finest < 0.002f, "angle_of: within two thousandths of a table step all the way round: " + std::to_string(finest));
  check(fx::half_turn(0) == 0 && fx::half_turn(200) == -56 && fx::half_turn(-200) == 56 && fx::half_turn(256 * 5 + 3) == 3 &&
            fx::half_turn(127) == 127 && fx::half_turn(128) == -128,
        "half_turn: the short way round, any number of turns");
  check(fx::length(3, -4) == 5 && fx::length(0, 0) == 0, "length: of a vector");

  check(fx::bounce(0, 10) == 0 && fx::bounce(4, 10) == 4 && fx::bounce(10, 10) == 10 && fx::bounce(13, 10) == 7 &&
            fx::bounce(20, 10) == 0 && fx::bounce(-3, 10) == 3 && fx::bounce(24, 10) == 4,
        "bounce: there and back, before 0 too");
  check(fx::ease(-2) == 0 && fx::ease(0) == 0 && fx::ease(0.5f) == 0.5f && fx::ease(1) == 1 && fx::ease(7) == 1 &&
            fx::ease(0.25f) == fx::smoothstep(0.25f),
        "ease: the smooth step, 0 before and 1 after");

  check(fx::decay(0) == 1 && fx::decay(-3) == 1 && fx::decay(8) == 0 && fx::decay(100) == 0 &&
            fx::decay(std::numeric_limits<float>::quiet_NaN()) == 1,
        "decay: 1 up to 0, 0 from 8");
  float furthest = 0, last = 1;
  bool falls = true;
  for (int i = 1; i < 800; i++) {
    const float x = float(i) * 0.01f, got = fx::decay(x);
    furthest = std::max(furthest, std::fabs(got - std::exp(-x)) / std::exp(-x));
    falls = falls && got <= last;
    last = got;
  }
  check(furthest < 0.0025f && falls, "decay: e^-x within a quarter of a percent, never rising: " + std::to_string(furthest));

  const auto rounded = [](fx::Colorf c) { return Rgb(fx::channel(c.r), fx::channel(c.g), fx::channel(c.b)); };
  check(rounded(fx::hsvf(0, 1, 1)) == Rgb(255, 0, 0) && rounded(fx::hsvf(1.0f / 3, 1, 1)) == Rgb(0, 255, 0) &&
            rounded(fx::hsvf(2.0f / 3, 1, 1)) == Rgb(0, 0, 255) && rounded(fx::hsvf(0.5f, 1, 1)) == Rgb(0, 255, 255) &&
            rounded(fx::hsvf(0.2f, 0, 0.5f)) == Rgb(128, 128, 128) && rounded(fx::hsvf(0.7f, 1, 0)) == Rgb(0, 0, 0) &&
            rounded(fx::hsvf(-0.75f, 1, 1)) == rounded(fx::hsvf(0.25f, 1, 1)) &&
            rounded(fx::hsvf(3.25f, 1, 1)) == rounded(fx::hsvf(0.25f, 1, 1)),
        "hsvf: the six corners, grey, black, a hue of any turn");

  static_assert(fx::word(Rgb(0x12, 0x34, 0x56)) == 0x563412 && fx::word(0x12, 0x34, 0x56) == 0x563412 &&
                    fx::color_of(0x563412) == Rgb(0x12, 0x34, 0x56),
                "word: red the lowest byte, as on the canvas");
  uint8_t pixel[4] = {9, 9, 9, 9};
  fx::write(pixel, 0x563412);
  check(pixel[0] == 0x12 && pixel[1] == 0x34 && pixel[2] == 0x56 && pixel[3] == 9, "write: three bytes, no more");
  bool mixed = true;
  uint32_t state = 12345;
  for (int i = 0; i < 200000; i++) {
    state = state * 1664525u + 1013904223u;
    const uint32_t a = state >> 8;
    state = state * 1664525u + 1013904223u;
    const uint32_t b = state >> 8, k = (state ^ uint32_t(i)) % 257;
    const Rgb from = fx::color_of(a), to = fx::color_of(b);
    const auto channel = [k](int x, int y) { return uint8_t((x * int(256 - k) + y * int(k)) >> 8); };
    mixed = mixed &&
            fx::between(a, b, k) == fx::word(Rgb(channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b)));
  }
  check(mixed && fx::between(0x102030, 0xFFFFFF, 0) == 0x102030 && fx::between(0x102030, 0xFFFFFF, 256) == 0xFFFFFF,
        "between: each channel k 256ths of the way, the ends at 0 and at 256");

  check(fx::hash_xy(0, 0) == 0x0u && fx::hash_xy(1, 0) == 0x821471d6u && fx::hash_xy(0, 1) == 0xc4ada425u &&
            fx::hash_xy(191, 63) == 0x99938c3au && fx::hash_xy(uint32_t(-1), uint32_t(-1)) == 0x2b94bbf1u,
        "hash_xy: the reference values");
  check(fx::unit_of(0) == 0.0f && fx::unit_of(0xffffffffu) == 16777215.0f / 16777216.0f && fx::unit_of(0x80000000u) == 0.5f,
        "unit_of: from 0 to just under 1");
  check(fx::unit(7, 3, 5) == fx::unit_of(fx::hash32(7, 3, 5)) && fx::unit(7, 3, 5, 9) == fx::unit_of(fx::hash32(7, 3, 5, 9)) &&
            fx::unit(7, 3, 5) != fx::unit(7, 3, 5, 9) && fx::unit_xy(-1, 63) == fx::unit_of(fx::hash_xy(uint32_t(-1), 63)),
        "unit, unit_xy: the hash of a draw, of a place");
}

// The smooth noise of the kit (fx/noise.h): a row at once and the cursor give the same floats, the noise stays between
// its draws and passes through them, and the lattice of bytes comes back after 64 points.
// An effect with several places (tour.h): the option names one of them, or leaves them all in turn.
void test_tour() {
  const auto place = [](const Params &params) { return fx::place_of(params, "world", {"cave", "forest", "castle"}); };
  check(place({}) == fx::kTour && place({{"world", "tour"}}) == fx::kTour, "tour: every place in turn by default");
  check(place({{"world", "cave"}}) == 0 && place({{"world", "castle"}}) == 2, "tour: the place that the option names");
  check(place({{"world", "moon"}}) == fx::kTour && place({{"arena", "cave"}}) == fx::kTour, "tour: an unknown place");
  check(fx::kLegacy[0] == Rgb::hex(0xa271ff) && fx::kLegacy[fx::kLegacySize - 1] == Rgb::hex(0xa23000),
        "palette: the ends of the legacy line");
}

// The look that the displays' screens share (look.h): the line of the legacy colours, the page dots.
void test_look() {
  Canvas canvas(40, 6), part(40, 6);
  const auto lit = [](const Canvas &c) {
    int count = 0;
    for (int y = 0; y < c.height(); y++)
      for (int x = 0; x < c.width(); x++)
        count += !(c.get(x, y) == Rgb());
    return count;
  };
  fx::color_line(canvas, 4, 2, 0, 5);
  check(canvas.get(0, 4) == fx::kLegacy[0] && canvas.get(4, 5) == fx::kLegacy[0] && canvas.get(5, 4) == fx::kLegacy[1] &&
            canvas.get(35, 4) == fx::kLegacy[0] && lit(canvas) == 80,
        "color_line: 5 pixels a colour, over the two rows only");
  fx::color_line(canvas, 4, 2, 80 * 3, 5, 80);
  check(canvas.get(1, 4) == fx::kLegacy[0] && canvas.get(2, 4) == fx::kLegacy[1], "color_line: a pixel every 80 ms");
  constexpr uint64_t kYear = 365ull * 24 * 3600 * 1000;
  fx::color_line(canvas, 4, 2, kYear, 8);
  fx::color_line(part, 10, 4, 20, 2, kYear, 8);
  bool same = lit(part) == 40;
  for (int x = 10; x < 30; x++)
    same = same && part.get(x, 4) == canvas.get(x, 4) && part.get(x, 5) == canvas.get(x, 5);
  check(same, "color_line: a part of the width has the colours of the whole line, after a year too");

  canvas.clear();
  fx::page_dots(canvas, 20, 1, 1, 0);
  check(lit(canvas) == 0, "page_dots: none for a single item");
  fx::page_dots(canvas, 20, 1, 3, 1);
  check(lit(canvas) == 12 && canvas.get(15, 1) == fx::kDimKhaki && canvas.get(19, 2) == fx::kKhaki &&
            canvas.get(24, 2) == fx::kDimKhaki && canvas.get(25, 1) == Rgb(),
        "page_dots: around their centre, the current one lit");
  canvas.clear();
  fx::page_dots(canvas, 20, 1, 3, 0, Align::LEFT);
  check(canvas.get(20, 1) == fx::kKhaki && canvas.get(29, 2) == fx::kDimKhaki && canvas.get(19, 1) == Rgb(),
        "page_dots: from their left edge");
}

// The textures of a place (stones.h), painted a few rows at a time.
struct TwoStones : fx::StonePatterns<2> {
  // The first pattern has two greys that are nearly the same, and white; the second one a colour per column.
  void paint(int rows) {
    paint_rows_(rows, [](int place, int pattern, int x, int y) {
      if (pattern == 1)
        return Rgb(uint8_t(x * 7), uint8_t(place), 0);
      return x == 0 && y == 0 ? Rgb(255, 255, 255) : x % 2 ? Rgb(40, 40, 40) : Rgb(41, 41, 41);
    });
  }
};

void test_stones() {
  TwoStones once, slowly;
  check(once.place() == -1, "stones: no place yet");
  once.begin(3);
  once.paint(TwoStones::kRows);
  slowly.begin(3);
  int steps = 0;
  for (; !slowly.ready(); steps++)
    slowly.paint(5);
  check(once.ready() && steps == (TwoStones::kRows + 4) / 5 && once.place() == 3, "stones: ready after the last row");
  bool same_texels = once.tones() == slowly.tones();
  for (int pattern = 0; pattern < TwoStones::kPatterns; pattern++)
    same_texels = same_texels && std::memcmp(once.texels(pattern), slowly.texels(pattern), 32 * 32) == 0;
  check(same_texels, "stones: the same ones whatever the rows of a step");
  check(once.tones() == 2 + 32, "stones: colours nearly the same share a tone, a pattern has its own");
  check(once.colors()[once.texels(0)[0]] == 0xffffff && once.colors()[once.texels(1)[31]] == (217u | 3u << 8),
        "stones: a pixel's colour, by its tone");
  check(once.brightest(0) == 255 && once.brightest(1) == 217, "stones: the brightest channel of a pattern");
}

// The frame in floats (frame.h). A coordinate that is not finite draws nothing, where int() of it differs between the
// ESP32, the PC and WebAssembly (its mirrors); rounded as round_js, -0.5 is the first pixel and width - 0.5 outside.
void test_frame() {
  std::vector<float> light(35 * 25 * 3, 0.0f);
  fx::Frame frame(light, 35, 25);
  const fx::Colorf white = {255, 255, 255};
  const float bad[] = {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                       -std::numeric_limits<float>::infinity()};
  for (float v : bad) {
    frame.set(v, 3, white);
    frame.set(3, v, white);
    frame.add(v, v, white, 1);
  }
  frame.set(34.5f, 0, white);
  frame.set(0, -0.51f, white);
  check(std::all_of(light.begin(), light.end(), [](float v) { return v == 0; }),
        "frame: nothing drawn for NaN, infinities and the edges");
  frame.set(-0.5f, -0.5f, white);
  frame.set(34.49f, 24.49f, white);
  check(light[0] == 255 && light[(24 * 35 + 34) * 3] == 255, "frame: the first and last pixels, rounded");

  // Lights add up as they are, past 255 too, and are rounded once: the pen would have rounded each.
  std::fill(light.begin(), light.end(), 0.0f);
  for (int i = 0; i < 4; i++)
    frame.add(1, 0, {1, 1, 100}, 0.4f);
  frame.add(1, 0, {0, 0, 200}, 1);
  frame.mix(1, 0, {0, 0, 0}, 0.5f);
  Canvas canvas(35, 25);
  frame.out(canvas);
  check(canvas.get(1, 0) == Rgb(1, 1, 180), "frame: rounded once, at the end");
  frame.add(1, 0, white, 9);
  frame.out(canvas);
  check(canvas.get(1, 0) == Rgb(255, 255, 255), "frame: bounded, at the end");

  // Lights between pixels, spots and beams: nothing outside nor for what is not a number, and the light is all there.
  std::fill(light.begin(), light.end(), 0.0f);
  for (float v : bad) {
    frame.splat(v, 3, white, 1);
    frame.splat(3, v, white, 1);
    frame.glow(v, 3, 4, white, 1);
    frame.glow(3, 3, v, white, 1);
    frame.beam({0, 24, v, v, 1, 1, 1, 1}, white);
  }
  frame.splat(35, 3, white, 1);
  frame.splat(3, -1, white, 1);
  frame.glow(-5, 3, 4, white, 1);
  frame.beam({0, 24, -9, -9, 2, 2, 1, 1}, white);
  check(std::all_of(light.begin(), light.end(), [](float v) { return v == 0; }), "frame: no light from outside");
  frame.splat(4.25f, 6.5f, {100, 0, 0}, 1);
  const auto red = [&](int x, int y) { return light[size_t(y * 35 + x) * 3]; };
  check(red(4, 6) == 37.5f && red(5, 6) == 12.5f && red(4, 7) == 37.5f && red(5, 7) == 12.5f, "frame: a light shared by four");
  frame.splat(-0.5f, 0, {100, 0, 0}, 1);
  check(red(0, 0) == 50, "frame: a light cut at the edge");
  std::fill(light.begin(), light.end(), 0.0f);
  frame.glow(10, 10, 4, {100, 0, 0}, 1);
  check(red(10, 10) == 100 && red(12, 10) == 56.25f && red(12, 10) == red(10, 8) && red(14, 10) == 0, "frame: a spot fades");
  std::fill(light.begin(), light.end(), 0.0f);
  frame.beam({0, 20, 5, 25, 1, 3, 1, 0.5f}, {100, 0, 0});
  check(red(5, 0) == 100 && red(6, 0) == 100 && red(7, 0) == 0 && red(15, 10) == 75 && red(25, 20) == 50 &&
            red(28, 20) == 50 && red(29, 20) == 0 && red(25, 21) == 0, "frame: a beam widens, moves and fades");
  std::fill(light.begin(), light.end(), 0.0f);

  static constexpr const char *const kFlag[] = {"rg.", "r.."};
  static constexpr Ink kInks[] = {{'r', {200, 10, 10}}, {'g', {10, 200, 10}}};
  std::fill(light.begin(), light.end(), 0.0f);
  frame.draw(drawing(kFlag), make_inks(kInks), 4.9f, 2);
  frame.draw(drawing(kFlag), make_inks(kInks), 10, 2, true);
  frame.draw(drawing(kFlag), make_inks(kInks), -1, 24);
  frame.out(canvas);
  check(canvas.get(4, 2) == Rgb(200, 10, 10) && canvas.get(5, 2) == Rgb(10, 200, 10) && canvas.get(4, 3) == Rgb(200, 10, 10) &&
            canvas.get(6, 2) == Rgb(), "frame: a drawing in letters, from the whole pixel under it");
  check(canvas.get(12, 2) == Rgb(200, 10, 10) && canvas.get(11, 2) == Rgb(10, 200, 10) && canvas.get(10, 2) == Rgb(),
        "frame: its mirror image");
  check(canvas.get(0, 24) == Rgb(10, 200, 10), "frame: a drawing cut at the edges");

  // The whole frame from one colour to another, a text, a piece of paper that turns.
  frame.fill({0, 0, 0}, {250, 25, 0});
  check(red(0, 0) == 0 && red(34, 0) == 0 && red(0, 5) == 50 && red(34, 5) == 50 && red(17, 24) == 240, "frame: filled, row by row");
  std::fill(light.begin(), light.end(), 0.0f);
  frame.text(2, 3, "I", 1, 1, {100, 0, 0});
  frame.text(-40, 3, "I", 1, 1, {100, 0, 0});
  const auto lit = [&] { return std::count_if(light.begin(), light.end(), [](float v) { return v > 0; }); };
  const auto once = lit();
  std::fill(light.begin(), light.end(), 0.0f);
  frame.text(2, 3, "I", 2, 3, {100, 0, 0});
  check(once > 6 && lit() == once * 6, "frame: a text, its pixels enlarged");
  check(fx::paper({100, 0, 0}, 0, 1000).r < 36 && fx::paper({100, 0, 0}, 250, 1000).r > 99 &&
            fx::paper({100, 0, 0}, 750, 1000).r > 99, "paper: dark on edge, bright flat, twice a period");

  // A shell: it rises, opens where the sky says, goes out; the same one whatever was drawn before.
  const fx::ShellSky sky{24, 10, 20, 8, 12, 4, 5};
  bool inside = true, dark = true;
  for (uint32_t number = 0; number < 40; number++) {
    std::fill(light.begin(), light.end(), 0.0f);
    dark &= fx::shell(frame, sky, 7, number, fx::kShellRiseMs - 1) == 0;
    const float flash = fx::shell(frame, sky, 7, number, fx::kShellRiseMs);
    dark &= flash > 0.49f && flash <= 0.5f;
    std::fill(light.begin(), light.end(), 0.0f);
    fx::shell(frame, sky, 7, number, fx::kShellRiseMs + 600);
    dark &= lit() > 20;
    for (int y = 0; y < 25; y++)
      for (int x = 0; x < 35; x++)
        inside &= red(x, y) == 0 || (x >= 4 && x <= 26 && y >= 2);
    std::fill(light.begin(), light.end(), 0.0f);
    dark &= fx::shell(frame, sky, 7, number, fx::kShellRiseMs + fx::kShellBurstMs) == 0 && lit() == 0;
  }
  check(dark, "shell: its flash when it opens, nothing once it is over");
  check(inside, "shell: its sparks within reach of where it opens");

  // Its colours: between two of them, and a gradient read at one place.
  static constexpr fx::Stop kSky[] = {{0, 0, 0, 100}, {0.5f, 100, 0, 0}, {1, 100, 200, 0}};
  const auto is = [](const fx::Colorf &c, float r, float g, float b) { return c.r == r && c.g == g && c.b == b; };
  check(is(fx::mix(fx::colorf(Rgb(10, 20, 30)), {20, 40, 31}, 0.5f), 15, 30, 30.5f), "colours in floats: between two");
  check(is(fx::gradient_at(kSky, 0.25f), 50, 0, 50) && is(fx::gradient_at(kSky, 0.75f), 100, 100, 0) &&
            is(fx::gradient_at(kSky, -3), 0, 0, 100) && is(fx::gradient_at(kSky, 7), 100, 200, 0),
        "gradient_at: between its stops, bounded at the ends");
  check(fx::wrapi(-1, 5) == 4 && fx::wrapi(5, 5) == 0 && fx::wrapi(-10, 5) == 0 && fx::wrapi(7, 5) == 2, "wrapi: a whole position");
  check(is(fx::scaled({10, 20, 30.5f}, 2), 20, 40, 61), "colours in floats: in a light");
  check(fx::rounded({-3, 99.5f, 300}) == Rgb(0, 100, 255), "colours in floats: rounded once and bounded");
  check(fx::part256(0) == 0 && fx::part256(0.999f) == 255 && fx::part256(1) == 256, "part256: 256 at 1 only");
}

void test_noise() {
  const auto draw = [](int column, int row) { return fx::unit(7, uint32_t(column), uint32_t(row)); };
  bool same = true, bounded = true, gentle = true;
  for (const float y : {0.0f, 0.25f, 3.7f, 41.0f}) {
    for (const float dx : {1.0f / 9, 0.37f, 1.0f}) {
      float row[64];
      fx::noise_row(row, 64, 2.5f, dx, y, draw);
      fx::NoiseCursor<decltype(draw)> cursor(y, draw);
      for (int i = 0; i < 64; i++) {
        same = same && row[i] == cursor.at(2.5f + float(i) * dx);
        bounded = bounded && row[i] >= 0 && row[i] < 1;
        gentle = gentle && (i == 0 || dx > 0.2f || std::fabs(row[i] - row[i - 1]) < 0.3f);
      }
    }
  }
  check(same, "noise: a row at once and the cursor, the same floats");
  check(bounded && gentle, "noise: between its draws, without a jump from a value to the next");
  float at_points[4];
  fx::noise_row(at_points, 4, 5, 1, 9, draw);
  check(at_points[0] == draw(5, 9) && at_points[3] == draw(8, 9), "noise: at a point of the grid, its draw");
  fx::NoiseCursor<decltype(draw)> below(-1.5f, draw);
  const float before = below.at(-2.5f), back = below.at(-7.25f);
  check(before >= 0 && before < 1 && back >= 0 && back < 1, "noise: the cursor below 0, and back");

  bool bytes = true, comes_back = true, close = true;
  for (int kind = 0; kind < 4; kind++)
    for (int i = 0; i < 300; i++) {
      const float x = float(i) * 0.37f - 20, y = float(i) * 0.11f + float(kind);
      const int v = fx::lattice_noise(kind, x, y);
      bytes = bytes && v >= 0 && v <= 255;
      comes_back = comes_back && v == fx::lattice_noise(kind, x + 64, y) && v == fx::lattice_noise(kind, x, y + 64);
    }
  check(bytes && comes_back, "lattice noise: bytes, the same 64 points further");
  check(fx::lattice_noise(3, 12, 30) == fx::LatticeRow(3, 30)[12], "lattice noise: at a point, its byte");
  const fx::LatticeColumns<40> columns(5, 2.4f);
  uint8_t out[40];
  columns.row(out, 2, 7.3f);
  for (int x = 0; x < 40; x++)
    close = close && std::abs(int(out[x]) - fx::lattice_noise(2, float(x) / 5 + 2.4f, 7.3f)) <= 2;
  check(close, "lattice noise: all the columns at once, as one place after the other");
}

// Cartoon figures: one outline around a group, none between its shapes; what has no room says so.
void test_toon() {
  namespace toon = fx::toon;
  constexpr Rgb kGold(240, 200, 40);
  constexpr int kInk = 1, kFirst = 2;  // colours of a palette
  toon::Toon shapes;
  uint8_t cells[900], again[900];
  const auto bake = [&](uint8_t *into, int room) {
    toon::Picture picture;
    picture.cells = into;
    picture.room = room;
    shapes.start(1).group().ellipse(-3, 0, 5, 4, kGold).ellipse(3, 0, 5, 4, kGold);
    shapes.bake(picture);
    return picture;
  };
  const toon::Picture picture = bake(cells, 900);
  check(picture.whole && !shapes.overflowed() && picture.w >= 18 && picture.w <= 22 && picture.h >= 9 && picture.h <= 13,
        "toon: a figure and its outline, whole");
  check(picture.palette[kInk] == toon::kOutline && picture.palette[kFirst] == kGold, "toon: its colours");
  bool joined = true;
  for (int x = -6; x <= 6; x++)
    joined = joined && picture.cell(x - picture.left, -picture.top) == kFirst;
  check(joined, "toon: no line between two shapes of a group");
  int first = 0;
  while (first < picture.w && picture.cell(first, -picture.top) == 0)
    first++;
  check(first < 2 && picture.cell(first, -picture.top) == kInk, "toon: the outline is around them");
  bake(again, 900);
  check(std::memcmp(cells, again, size_t(picture.w * picture.h)) == 0, "toon: the same pose, the same picture");
  check(!bake(again, 40).whole, "toon: a picture without room says so");
  shapes.start(1).group();
  for (int i = 0; i < 100; i++)
    shapes.ellipse(0, 0, 2, 2, kGold);
  check(shapes.overflowed(), "toon: too many shapes say so");
}

// The lights of the pen on any place and of any size: a large one is drawn from a table, several shadows in one pass.
void test_lights() {
  using Pen = fx::Pen<48, 32>;
  Rng rng(7);
  bool lit = true, shaded = true;
  for (int round = 0; round < 300; round++) {
    Canvas expected(48, 32), canvas(48, 32);
    for (int i = 0; i < 48 * 32 * 3; i++)
      expected.data()[i] = canvas.data()[i] = uint8_t(rng.next());
    Pen pen(canvas.data()), other(expected.data());
    const auto spot = [&rng]() {
      const float x = fx::rangef(rng, -20, 68);
      const float y = fx::rangef(rng, -20, 52);
      const float r = rng.below(8) == 0 ? 0.0f : fx::rangef(rng, 0.2f, 36);
      return Pen::Spot{x, y, r};
    };
    const Pen::Spot a = spot();
    const uint32_t draw = rng.next();
    const Rgb c(uint8_t(draw), uint8_t(draw >> 8), uint8_t(draw >> 16));
    // As its comment says it, a pixel at a time: (1 - q)^2 of the colour, q in 128ths, the place in 16ths of a pixel.
    if (a.r > 0.1f) {
      const int x16 = fx::pen::round(a.x * 16), y16 = fx::pen::round(a.y * 16), reach = int(a.r * a.r * 256);
      for (int y = 0; y < 32; y++)
        for (int x = 0; x < 48; x++) {
          const int dx = x * 16 - x16, dy = y * 16 - y16, square = dx * dx + dy * dy;
          if (square >= reach || float(y) < a.y - a.r || float(y) > a.y + a.r)
            continue;
          const int fall = fx::pen::kFall.at[uint32_t(square) * ((1u << 31) / uint32_t(reach)) >> 24];
          uint8_t *q = other.at(x, y);
          q[0] = fx::pen::byte(q[0] + ((c.r * fall + 128) >> 8));
          q[1] = fx::pen::byte(q[1] + ((c.g * fall + 128) >> 8));
          q[2] = fx::pen::byte(q[2] + ((c.b * fall + 128) >> 8));
        }
    }
    pen.glow(a.x, a.y, a.r, c, 1);
    lit = lit && std::memcmp(expected.data(), canvas.data(), 48 * 32 * 3) == 0;
    const Pen::Spot spots[3] = {spot(), spot(), spot()};
    for (const Pen::Spot &s : spots)
      other.glow(s.x, s.y, s.r, -c.r, -c.g, -c.b);
    pen.shadows(spots, c);
    shaded = shaded && std::memcmp(expected.data(), canvas.data(), 48 * 32 * 3) == 0;
  }
  check(lit, "pen: a glow of any size is the same as a pixel at a time");
  check(shaded, "pen: shadows in one pass are the negative glows one after the other");
}

// Strokes over one another: the same picture whether each is worked out alone (a group each) or knows what hides it.
void test_toon_hidden() {
  namespace toon = fx::toon;
  Rng rng(11);
  bool same = true, toned = false;
  static toon::Toon figure;
  for (int round = 0; round < 200; round++) {
    float at[12][6];
    for (auto &stroke : at) {
      for (int i = 0; i < 4; i++)
        stroke[i] = fx::rangef(rng, -12, 12);
      stroke[4] = fx::rangef(rng, 0.5f, 6);
      stroke[5] = fx::rangef(rng, 0.5f, 6);
      if (rng.below(4) == 0)
        stroke[2] = stroke[0], stroke[3] = stroke[1];  // a disc
      else if (rng.below(6) == 0)
        stroke[2] = stroke[0];  // straight down
    }
    const float turn = round % 2 ? fx::rangef(rng, 0, 256) : 0.0f;
    std::vector<uint8_t> cells[2];
    toon::Picture pictures[2];
    for (int apart = 0; apart < 2; apart++) {
      cells[apart].assign(64 * 64, 0);
      pictures[apart].cells = cells[apart].data();
      pictures[apart].room = 64 * 64;
      figure.start(1).push(0, 0, turn, round % 3 ? 1.0f : -1.0f).group(0);
      int hue = 0;
      for (const auto &s : at) {
        if (apart)
          figure.group(0);
        const uint8_t level = uint8_t(60 + 12 * hue++);
        figure.stroke(s[0], s[1], s[2], s[3], s[4], s[5], toon::Tones(Rgb(level, 0, 0), Rgb(level, 90, 0), Rgb(level, 0, 90)));
      }
      figure.pop().bake(pictures[apart]);
      same = same && pictures[apart].whole;
    }
    same = same && !figure.overflowed() && pictures[0].w == pictures[1].w && pictures[0].h == pictures[1].h && cells[0] == cells[1];
    toned = toned || *std::max_element(cells[0].begin(), cells[0].end()) > 20;
  }
  check(same && toned, "toon: what the strokes hide does not change the picture");
}

int main() {
  test_toon();
  test_toon_hidden();
  test_lights();
  test_noise();
  test_frame();
  test_tour();
  test_look();
  test_stones();
  test_fx_shared();
  test_pen();
  test_drawing();
  test_fx_helpers();
  test_scrolled_text();
  test_angles();
  test_text();
  test_fx_bounds();
  test_font_without_question_mark();
  test_rng();
  test_alignment();
  test_clipping();
  test_colors();
  test_sin_phase();
  test_gradient();
  test_draw_glyph();
  std::printf("gfx: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
