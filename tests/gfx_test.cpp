// Native tests of the drawing kit: the text's UTF-8 decoding (Latin-1 letters, French typography, other or truncated
// sequences), a font without '?', the generator's bounds, and the gradient with fewer than two stops.
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

#include "../components/zilloscope_fonts/font_hud_5.h"
#include "../components/zilloscope_fx/fx.h"
#include "../components/zilloscope_gfx/canvas.h"
#include "../components/zilloscope_gfx/rng.h"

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
  check(canvas.text_width(HUD_5, text) == canvas.text_width(HUD_5, ascii) && drawn(text) == drawn(ascii),
        "text: " + what);
}

void test_text() {
  same("caf\xC3\xA9 \xC3\x89t\xC3\xA9", "cafe Ete", "Latin-1 letters without their accents");
  same("\xC5\x93uf", "ouf", "oe");
  same("12\xC2\xB0", "12\x7F", "the degree sign in its slot");
  same("a\xC2\xA0" "b", "a b", "no-break space");
  same("prix\xE2\x80\xAF:", "prix :", "narrow no-break space (French typography before : ; ! ?)");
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
  check(canvas.text_width(digits, "A") == canvas.text_width(digits, "0"), "font without '?': its first glyph");
}

void test_rng() {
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

void test_gradient() {
  const std::vector<uint8_t> one = fx::gradient({{0.0f, 10, 20, 30}}, 4);
  check(one.size() == 12 && one[9] == 10 && one[10] == 20 && one[11] == 30, "gradient: one stop, its colour");
  const std::vector<uint8_t> none = fx::gradient({}, 3);
  check(none.size() == 9 && none[0] == 0 && none[8] == 0, "gradient: no stop, black");
  const std::vector<uint8_t> two = fx::gradient({{0.0f, 0, 0, 0}, {1.0f, 200, 100, 50}}, 3);
  check(two[0] == 0 && two[6] == 200 && two[7] == 100 && two[8] == 50, "gradient: its two ends");
}

}  // namespace

int main() {
  test_text();
  test_font_without_question_mark();
  test_rng();
  test_gradient();
  std::printf("gfx: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
