# The canvas's kit

The RGB888 surface that every screen, view and effect draws on, and what goes with it: plain shapes, texts, pictures,
drawings in letters, whole-number maths. In C++17 without any platform dependency, the same pixels on the ESP32,
natively and in WebAssembly. The effects draw mostly with the kit above it:
[`../zilloscope_fx/README.md`](../zilloscope_fx/README.md).

Everything is in the namespace `zilloscope`. A function added here has its native test (`tests/gfx_test.cpp`) and its
row below.

| Header | What it has |
|---|---|
| `canvas.h` | `Canvas`: `width`, `height`, `data`, `clear`, `set`, `get`, `rect`, `fill_rect`, `hline`, `vline`, `line`, `circle`, `fill_circle`, `blit` (another canvas copied into it), `text` with a `Font` and an `Align`, in UTF-8. `text_width(font, text, scale)`; `text_glyphs` and `draw_glyph` for a text drawn letter by letter; `draw_rows(canvas, rows, x, y, color, scale)` for a small picture in one colour written as rows of `#` |
| `color.h` | `Rgb` and `Rgb::hex`; `hsv(h, s, v)`, `scale(color, factor)`, `mix(a, b, amount)`, all on whole numbers from 0 to 255 |
| `rng.h` | `Rng` (xorshift32), the generator that every scene is given: `next()`, `below(bound)`, `range(low, high)`, both included |
| `raster.h` | `for_line`, `for_circle`, `for_disc`: the pixels of a shape, for any surface |
| `drawing.h` | pixel art in letters, below |
| `font.h` | `Font`, the format of the fonts made by `tools/make_font.py` |
| `int_math.h` | `div_round`, `floor_div` (divisions rounded to the nearest, down), `isqrt` |
| `angle.h` | compass angles in whole numbers: `sin_q14`, `cos_q14` (and `_fine`, in sixteenths of a degree), `bearing_deg` |
| `scroll.h` | `ScrolledText`, a line longer than its column; `scroll_shift` |
| `picture.h`, `icon.h`, `remote_icon.h`, `image_decoder.h`, `jpeg_decoder.h`, `transition.h` | pictures, animated icons, their decoding and the transitions: for the screens and the modes |

The core's hashes are in `../zilloscope/hash.h`: `fnv1a` (bytes, a text), `mix32` and `lowbias32` (a number whose bits are
stirred).

## Drawings in letters (`drawing.h`)

Pixel art kept in a header of its own, `<type>_art.h`, and changed by hand without touching the code: rows of letters,
one per pixel, `.` transparent, and a table that gives each letter its colour. All of it stays in flash.

| Function | What it gives |
|---|---|
| `drawing(rows)` | the `Drawing`, its size taken from the rows |
| `Ink`, `make_inks(table)` | a letter and its colour; the colours of a drawing |
| `change_inks(inks, table)` | the same with some letters in another colour: a variant |
| `DRAWING_CHECK(rows, inks)` | stops the build at rows of different lengths or at a letter without a colour |

The pen (`../zilloscope_fx/pen.h`: `draw`, `draw_scaled`, `letters`) and the float frame
(`../zilloscope_fx/frame.h`: `draw`) draw them.
