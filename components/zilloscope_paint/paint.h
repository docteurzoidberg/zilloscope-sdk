#pragma once
// The drawing operations of the paint feature (PLAN-WEB, study E3): a byte format, read and drawn on a Canvas. No
// platform dependency; the page draws with the same rules (web/common/paint.ts), checked by tests/paint/vectors.txt.
//
// A batch is a sequence of operations, little endian, each starting with its code:
//   CLEAR   1  r g b                                  the whole canvas in one colour
//   STROKE  2  size r g b  x:i16 y:i16  n:u8  then n - 1 points as (dx:i8, dy:i8) from the previous one
//              the brush stamped on every pixel of the lines between the points (n = 1: one stamp)
//   SPAN    3  x:i16 y:i16  n:u8  then n colours (r g b)   a run of pixels to the right (image import)
// Coordinates may lie outside the canvas: what falls outside is not drawn.
//
// Opaque and stateless: stamping a pixel twice changes nothing, and a stroke cut in two at a shared point draws
// the same pixels as the whole stroke. The page sends a gesture in pieces, each starting where the last one ended,
// and the display ends up with the same pixels however the pieces were cut.
//
// A batch is read whole before it is drawn: an invalid one draws nothing. Its work (pixels written, a brush
// stamp counting size x size) is bounded, to keep the device's step short: the page splits heavier gestures.
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "../zilloscope_gfx/canvas.h"

namespace zilloscope::paint {

enum class Op : uint8_t { CLEAR = 1, STROKE = 2, SPAN = 3 };

constexpr uint8_t kMaxBrush = 16;
// Work of a batch at most, in pixel writes.
constexpr uint32_t kMaxWork = 32768;
// A clear's work, whatever the canvas: two at most in a batch (each a pass over the canvas, 12 288 pixels on the
// largest display), where 255 of them in one message held the device's loop for hundreds of milliseconds.
constexpr uint32_t kClearWork = kMaxWork / 2;

// The work of a batch, or -1 if it is invalid (unknown code, truncated, brush size out of 1..kMaxBrush, no point
// or no pixel) or over kMaxWork.
int32_t measure(const uint8_t *ops, size_t length);
// Draws a batch: false, and nothing drawn, if measure() refuses it.
bool apply(Canvas &canvas, const uint8_t *ops, size_t length);

// The brush: a disc of size pixels across, centred on (x, y) (for an even size, one pixel more to the right and
// below). Size 1 is a pixel, 2 a square, 3 a plus.
void stamp(Canvas &canvas, int x, int y, uint8_t size, Rgb color);
// The brush on every pixel of the line from (x0, y0) to (x1, y1), both included (Bresenham).
void line(Canvas &canvas, int x0, int y0, int x1, int y1, uint8_t size, Rgb color);

// Encodes operations. Strokes too long or too fast for the format (255 points, deltas of 127) are cut into several
// STROKE operations sharing their end points: where a long jump is cut, the two lines may differ from a single one
// by a pixel. The page cuts by the same rule, so the device, the mirrors and the page still draw alike.
class Writer {
 public:
  using Point = std::pair<int, int>;

  void clear(Rgb color);
  void stroke(uint8_t size, Rgb color, const std::vector<Point> &points);
  void span(int x, int y, const std::vector<Rgb> &colors);

  const std::vector<uint8_t> &bytes() const { return this->bytes_; }

 private:
  void i16_(int value);
  void rgb_(Rgb color);

  std::vector<uint8_t> bytes_;
};

}  // namespace zilloscope::paint
