#include "setup_screen.h"

#include <algorithm>
#include <vector>

#include "../zilloscope_fonts/fonts.h"

namespace zilloscope {

namespace {

// The screens' smallest font, as the unavailable screen (unavailable.cpp)
const Font &kFont = fonts::HUD_5;
const Rgb kTitle(0, 170, 255);
const Rgb kStep(120, 120, 120);
const Rgb kText(255, 255, 255);

// The instruction's lines: its words, as many on a line as fit in `width`; a word wider than the line alone on it.
std::vector<std::string> wrap(const std::string &text, int width) {
  std::vector<std::string> lines;
  std::string line;
  size_t start = 0;
  while (start < text.size()) {
    size_t end = text.find(' ', start);
    if (end == std::string::npos)
      end = text.size();
    const std::string word = text.substr(start, end - start);
    start = end + 1;
    if (word.empty())
      continue;
    const std::string longer = line.empty() ? word : line + " " + word;
    if (line.empty() || text_width(kFont, longer.c_str()) <= width) {
      line = longer;
    } else {
      lines.push_back(line);
      line = word;
    }
  }
  if (!line.empty())
    lines.push_back(line);
  return lines;
}

}  // namespace

void draw_setup(Canvas &canvas, const std::string &title, size_t step, size_t count, const std::string &instruction) {
  canvas.clear();
  const int width = canvas.width(), height = canvas.height();
  const int line = kFont.line_height;
  // The title twice as large when it fits, with the rest below it
  const int scale = text_width(kFont, title.c_str(), 2) <= width - 2 && height >= 6 * line ? 2 : 1;
  std::vector<std::string> lines = wrap(instruction, width - 2);
  const std::string counter = "STEP " + std::to_string(step + 1) + "/" + std::to_string(std::max<size_t>(count, 1));
  // What fits above the bar (the bottom row and a row of space): the title, the counter, then the instruction
  const int room = height - 2;
  const int head = line * scale + line;
  const size_t fit = room > head ? size_t((room - head) / line) : 0;
  if (lines.size() > fit)
    lines.resize(fit);
  const int block = head + int(lines.size()) * line;
  int y = std::max(0, (room - block) / 2);
  canvas.text(width / 2, y, kFont, title.c_str(), kTitle, scale, Align::CENTER);
  y += line * scale;
  canvas.text(width / 2, y, kFont, counter.c_str(), kStep, 1, Align::CENTER);
  y += line;
  for (const std::string &text : lines) {
    canvas.text(width / 2, y, kFont, text.c_str(), kText, 1, Align::CENTER);
    y += line;
  }
  // The bar: the steps done and this one, along the bottom row
  if (count > 0) {
    const int done = int(size_t(width) * std::min(step + 1, count) / count);
    canvas.hline(0, height - 1, done, kTitle);
    canvas.hline(done, height - 1, width - done, Rgb(30, 30, 30));
  }
}

}  // namespace zilloscope
