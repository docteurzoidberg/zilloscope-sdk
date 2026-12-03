// Native tests of the paint operations (components/zilloscope_paint/paint.h): the brush shapes, the same pixels
// however a stroke is cut, the refused batches, and the vectors shared with the page's TypeScript
// (tests/paint/vectors.txt; --record rewrites their expect lines).
//
//   zs_paint_test <vectors.txt> [--record]
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../components/zilloscope_paint/paint.h"

using zilloscope::Canvas;
using zilloscope::Rgb;
namespace paint = zilloscope::paint;

namespace {

int g_failures = 0;

void check(bool ok, const std::string &what) {
  if (!ok) {
    std::printf("FAIL %s\n", what.c_str());
    g_failures++;
  }
}

uint32_t crc32(const uint8_t *data, size_t length) {
  uint32_t crc = 0xFFFFFFFF;
  for (size_t i = 0; i < length; i++) {
    crc ^= data[i];
    for (int k = 0; k < 8; k++)
      crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
  }
  return ~crc;
}

bool same(const Canvas &a, const Canvas &b) {
  return a.width() == b.width() && a.height() == b.height() &&
         std::memcmp(a.data(), b.data(), size_t(a.width()) * a.height() * 3) == 0;
}

// The lit pixels of a canvas as rows of '#' and '.'.
std::string picture(const Canvas &canvas) {
  std::string out;
  for (int y = 0; y < canvas.height(); y++) {
    for (int x = 0; x < canvas.width(); x++)
      out += canvas.get(x, y) == Rgb() ? '.' : '#';
    out += '\n';
  }
  return out;
}

void test_brushes() {
  const Rgb white(255, 255, 255);
  const char *expected[] = {
      // size 1, 2, 3, 4, 5 on a 7 x 7 canvas centred on (3, 3)
      ".......\n.......\n.......\n...#...\n.......\n.......\n.......\n",
      ".......\n.......\n.......\n...##..\n...##..\n.......\n.......\n",
      ".......\n.......\n...#...\n..###..\n...#...\n.......\n.......\n",
      ".......\n.......\n...##..\n..####.\n..####.\n...##..\n.......\n",
      ".......\n..###..\n.#####.\n.#####.\n.#####.\n..###..\n.......\n",
  };
  for (uint8_t size = 1; size <= 5; size++) {
    Canvas canvas(7, 7);
    paint::stamp(canvas, 3, 3, size, white);
    check(picture(canvas) == expected[size - 1], "brush " + std::to_string(size) + ":\n" + picture(canvas));
  }
}

// A stroke sent whole, then in pieces sharing their end points: the same pixels, for every way to cut it.
void test_cut_strokes() {
  const std::vector<paint::Writer::Point> points = {{2, 3}, {9, 5}, {12, 14}, {4, 20}, {30, 22}, {33, 1}, {20, 8}};
  for (uint8_t size : {1, 2, 3, 6}) {
    Canvas whole(35, 25);
    paint::Writer writer;
    writer.stroke(size, Rgb(200, 100, 50), points);
    check(paint::apply(whole, writer.bytes().data(), writer.bytes().size()), "cut: whole stroke drawn");
    for (unsigned mask = 0; mask < (1u << (points.size() - 2)); mask++) {
      Canvas pieces(35, 25);
      std::vector<paint::Writer::Point> piece = {points[0]};
      for (size_t i = 1; i < points.size(); i++) {
        piece.push_back(points[i]);
        if (i == points.size() - 1 || (mask & (1u << (i - 1)))) {
          paint::Writer one;  // a batch of its own, as the page sends them
          one.stroke(size, Rgb(200, 100, 50), piece);
          paint::apply(pieces, one.bytes().data(), one.bytes().size());
          piece = {points[i]};
        }
      }
      if (!same(whole, pieces)) {
        check(false, "cut: size " + std::to_string(size) + ", cuts " + std::to_string(mask));
        break;
      }
    }
  }
}

// Draws a writer's operations one by one (their work may exceed a batch's); how many there were.
size_t apply_each(Canvas &canvas, const paint::Writer &writer) {
  size_t at = 0, operations = 0;
  const auto &bytes = writer.bytes();
  while (at < bytes.size()) {
    const size_t length = 10 + size_t(bytes[at + 9] - 1) * 2;
    check(paint::apply(canvas, bytes.data() + at, length), "split: each operation valid");
    at += length;
    operations++;
  }
  return operations;
}

void test_writer_splits() {
  // 600 points: cut every 255, the same pixels as the lines drawn one by one.
  std::vector<paint::Writer::Point> points;
  for (int i = 0; i < 600; i++)
    points.push_back({10 + (i * 7) % 100, 10 + (i % 3) * 20});  // deltas within an i8
  paint::Writer many;
  many.stroke(1, Rgb(1, 2, 3), points);
  Canvas encoded(192, 64), direct(192, 64);
  for (size_t i = 1; i < points.size(); i++)
    paint::line(direct, points[i - 1].first, points[i - 1].second, points[i].first, points[i].second, 1, Rgb(1, 2, 3));
  check(apply_each(encoded, many) == 3, "split: 600 points in 3 operations");
  check(same(encoded, direct), "split: 600 points, same pixels as the lines");

  // A jump of 600 pixels: 5 deltas of at most 127, through the points a + (b - a) * k / 5 (rounded toward zero),
  // which the page computes the same way.
  paint::Writer jump;
  jump.stroke(1, Rgb(1, 2, 3), {{-300, 30}, {300, 31}});
  Canvas jumped(192, 64), lines(192, 64);
  int x = -300, y = 30;
  for (int k = 1; k <= 5; k++) {
    const int nx = -300 + 600 * k / 5, ny = 30 + 1 * k / 5;
    paint::line(lines, x, y, nx, ny, 1, Rgb(1, 2, 3));
    x = nx;
    y = ny;
  }
  check(apply_each(jumped, jump) == 1 && jump.bytes().size() == 10 + 5 * 2, "split: jump in one operation of 6 points");
  check(same(jumped, lines), "split: jump, same pixels as its 5 lines");
}

void test_refused() {
  Canvas canvas(35, 25);
  const Canvas blank(35, 25);
  auto refused = [&](std::vector<uint8_t> bytes, const char *what) {
    check(paint::measure(bytes.data(), bytes.size()) < 0 && !paint::apply(canvas, bytes.data(), bytes.size()) &&
              same(canvas, blank),
          std::string("refused: ") + what);
  };
  refused({9}, "unknown code");
  refused({1, 255, 0}, "truncated clear");
  refused({2, 0, 255, 0, 0, 1, 0, 1, 0, 1}, "brush 0");
  refused({2, 17, 255, 0, 0, 1, 0, 1, 0, 1}, "brush 17");
  refused({2, 1, 255, 0, 0, 1, 0, 1, 0, 0}, "no point");
  refused({2, 1, 255, 0, 0, 1, 0, 1, 0, 3, 1, 1}, "points missing");
  refused({3, 0, 0, 0, 0, 0}, "empty span");
  refused({3, 0, 0, 0, 0, 2, 255, 0, 0}, "span short of a colour");
  // A valid stroke, then garbage: nothing of the batch is drawn.
  refused({2, 1, 255, 0, 0, 1, 0, 1, 0, 1, 7}, "valid stroke then unknown code");
  // Work: a brush of 16 over 128 pixels is 32768 writes, the limit; one pixel more is refused.
  std::vector<uint8_t> heavy = {2, 16, 255, 0, 0, 0, 0, 0, 0, 2, 127, 0};
  check(paint::measure(heavy.data(), heavy.size()) == 32768, "work: at the limit");
  heavy.insert(heavy.end(), {2, 1, 255, 0, 0, 0, 0, 0, 0, 1});
  refused(heavy, "work over the limit");
  // A clear counts half the limit: two in a batch, not three (255 of them held the device's loop).
  const std::vector<uint8_t> two = {1, 1, 2, 3, 1, 4, 5, 6};
  check(paint::measure(two.data(), two.size()) == int32_t(paint::kMaxWork), "work: two clears");
  refused({1, 1, 2, 3, 1, 4, 5, 6, 1, 7, 8, 9}, "work: three clears");
}

// The shared vectors.
struct Scenario {
  std::string name;
  int width{0}, height{0};
  paint::Writer writer;
  size_t expect_line{0};
  std::string expect;
};

Rgb parse_rgb(const std::string &hex) { return Rgb::hex(uint32_t(std::stoul(hex, nullptr, 16))); }

paint::Writer::Point parse_point(const std::string &text) {
  const size_t comma = text.find(',');
  return {std::stoi(text.substr(0, comma)), std::stoi(text.substr(comma + 1))};
}

void test_vectors(const char *path, bool record) {
  std::ifstream in(path);
  if (!in) {
    check(false, std::string("vectors: cannot read ") + path);
    return;
  }
  std::vector<std::string> lines;
  for (std::string line; std::getline(in, line);)
    lines.push_back(line);
  std::vector<Scenario> scenarios;
  for (size_t i = 0; i < lines.size(); i++) {
    std::istringstream words(lines[i]);
    std::string word;
    if (!(words >> word) || word[0] == '#')
      continue;
    if (word == "scenario") {
      scenarios.emplace_back();
      words >> scenarios.back().name >> scenarios.back().width >> scenarios.back().height;
      continue;
    }
    if (scenarios.empty())
      continue;
    Scenario &s = scenarios.back();
    if (word == "clear") {
      words >> word;
      s.writer.clear(parse_rgb(word));
    } else if (word == "stroke") {
      int size;
      std::string color;
      words >> size >> color;
      std::vector<paint::Writer::Point> points;
      while (words >> word)
        points.push_back(parse_point(word));
      s.writer.stroke(uint8_t(size), parse_rgb(color), points);
    } else if (word == "span") {
      int x, y;
      words >> x >> y;
      std::vector<Rgb> colors;
      while (words >> word)
        colors.push_back(parse_rgb(word));
      s.writer.span(x, y, colors);
    } else if (word == "expect") {
      s.expect_line = i;
      s.expect = lines[i].substr(lines[i].find("expect") + 7);
    }
  }
  for (auto &s : scenarios) {
    Canvas canvas(uint16_t(s.width), uint16_t(s.height));
    const auto &bytes = s.writer.bytes();
    std::string hex;
    char buffer[16];
    for (uint8_t byte : bytes) {
      std::snprintf(buffer, sizeof(buffer), "%02x", byte);
      hex += buffer;
    }
    // Drawn operation by operation: a scenario's whole may exceed one batch's work.
    size_t at = 0;
    bool valid = true;
    while (at < bytes.size()) {
      size_t length = 0;
      switch (paint::Op(bytes[at])) {
        case paint::Op::CLEAR: length = 4; break;
        case paint::Op::STROKE: length = 10 + size_t(bytes[at + 9] - 1) * 2; break;
        case paint::Op::SPAN: length = 6 + size_t(bytes[at + 5]) * 3; break;
      }
      valid = valid && paint::apply(canvas, bytes.data() + at, length);
      at += length;
    }
    check(valid, "vectors " + s.name + ": every operation valid");
    std::snprintf(buffer, sizeof(buffer), "%08x", crc32(canvas.data(), size_t(s.width) * s.height * 3));
    const std::string actual = hex + " " + buffer;
    if (record) {
      lines[s.expect_line] = "expect " + actual;
    } else {
      check(s.expect == actual, "vectors " + s.name + ": expected " + s.expect + ", got " + actual);
    }
  }
  if (record) {
    std::ofstream out(path);
    for (const auto &line : lines)
      out << line << '\n';
    std::printf("paint vectors: %zu scenario(s) recorded\n", scenarios.size());
  }
  check(!scenarios.empty(), "vectors: no scenario");
}

}  // namespace

int main(int argc, char **argv) {
  if (argc < 2) {
    std::printf("usage: zs_paint_test <vectors.txt> [--record]\n");
    return 2;
  }
  test_brushes();
  test_cut_strokes();
  test_writer_splits();
  test_refused();
  test_vectors(argv[1], argc > 2 && std::strcmp(argv[2], "--record") == 0);
  std::printf("paint: %d failure(s)\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
