# The effects' kit

What the core offers to every effect, for a display of any size. Look here before writing a function of maths or of
drawing: the same thing often has another name. The headers say more about each (ranges, precision, cost); the fast
ways to draw and the measurements are in [`PERFORMANCE.md`](PERFORMANCE.md), and the canvas, the pictures and the
drawings in letters in [`../zilloscope_gfx/README.md`](../zilloscope_gfx/README.md).

Everything is in the namespace `zilloscope::fx`, in C++17 without any platform dependency, and gives the same floats on
the ESP32, natively and in WebAssembly. A function added here has its native test (`tests/gfx_test.cpp`) and its row
below.

| Header | For |
|---|---|
| [`fx.h`](#fxh-maths-and-colours) | the maths and the colours of any effect |
| [`pen.h`](#penh-pixel-art) | pixel art: integers in the inner loops, light in 256ths |
| [`toon.h`](#toonh-cartoon-figures) | cartoon figures: shapes with a dark outline, baked into a picture once a pose |
| [`frame.h`](#frameh-soft-scenes-in-floats) | soft scenes blended in floats: faint lights that add up |
| [`shells.h`](#shellsh-fireworks) | fireworks for a small display, over a frame in floats |
| [`cycles.h`](#cyclesh-randomness-from-the-time) | particles and events: every draw from a seed and the time |
| [`noise.h`](#noiseh-smooth-noise) | textures, clouds, water |
| [`tour.h`](#tourh-stonesh-paletteh) | an effect that takes several places in turn |
| [`stones.h`](#tourh-stonesh-paletteh) | walls, floors and ceilings seen from inside |
| [`palette.h`](#tourh-stonesh-paletteh) | the colours of the multicolour line, which the displays share |
| [`look.h`](#lookh-screens-and-views) | the screens and the views: the colours of their texts and gauges, the line, the page dots |
| [`life.h`, `brick_game.h`, `rock_game.h`](#the-shared-games) | the games that the effects of several displays play |
| `hot.h` | first line of every effect's source file: `-O2` in a firmware built with `-Os`, the same pixels |

## `fx.h`: maths and colours

An angle is in steps of the sine table: 256 a turn.

### Numbers

| Function | What it gives |
|---|---|
| `floor(v)` | `std::floor`, exact, without its library call |
| `sqrt(v)`, `divide(a, b)` | the square root (of 0 or more) and the division, the same floats without a library call |
| `length(x, y)` | the length of a vector (`std::hypot` is not the same float everywhere) |
| `round_js(v)` | the nearest whole number, halves up, as JavaScript's `Math.round` |
| `clamp01(v)` | bounded to 0..1 |
| `lerp(a, b, t)` | from a (`t` = 0) to b (`t` = 1), and beyond |
| `min(a, b)`, `max(a, b)` | of two integers of different types: `std::min(t, 7000u)` builds on the PC and fails for the ESP32 |
| `wrapf(x, n)`, `wrapi(x, n)` | a position in a looping world, 0 to n: in floats, or whole and exact |
| `bounce(v, n)` | there and back between 0 and n |
| `smoothstep(t)`, `smoothstep(a, b, v)` | the smooth step 3t² - 2t³: of t in 0..1; of v between a and b, 0 before and 1 after |
| `ease(t)` | the smooth step of any t: 0 before 0, 1 after 1 |
| `decay(x)` | e^-x for x of 0 or more, within a quarter of a percent |
| `below(rng, n)`, `rangef(rng, low, high)` | a draw of the generator: a whole number in 0..n-1, a float from low to high (excluded) |
| `load4(p)`, `store4(p, v)` | four bytes at once, at an address multiple of 4 |

### Angles and time

| Function | What it gives |
|---|---|
| `isin(a)`, `icos(a)`, `isin8(a)` | the sine table at a whole angle: -1 to 1, or -127 to 127 |
| `wave(a)`, `cowave(a)` | the sine and the cosine between the steps of the table |
| `kUnits`, `units(radians)` | the table's steps in a radian; radians as a whole angle |
| `turn_of(x, y)` | the direction of a vector, 0 to 256: the quick arctangent, within a quarter of a step |
| `angle_of(x, y)` | the same from -128 to 128, within a thousandth of a step: for what steers a game or fills a table |
| `half_turn(a)` | an angle brought back between -128 and 128: how far to turn, and which way |
| `turn(now, period_ms)` | a whole angle that goes round once a period |
| `table_phase(now, rate)` | an angle turning at `rate` thousandths of a step a second |
| `sin_phase(phase, period)`, `cos_phase` | the sine and the cosine of a fraction of a turn |
| `tmul(now, num, den)` | `now * num / den`, whole |
| `Pace` | the effect's `speed` option: `pace_(params)`, then `pace_.at(elapsed_ms)` |

Those that take a time are exact however long the display has run, where a float of milliseconds loses its fraction.

### Colours

| Function | What it gives |
|---|---|
| `channel(v)` | a channel rounded once and bounded to 0..255 |
| `Colorf`, `colorf(rgb)` | a colour in floats, 0 to 255 a channel, not rounded yet; from a whole one |
| `mix(a, b, k)`, `scaled(c, k)` | between two colours in floats, k of the second; one in a light of k |
| `hsvf(h, s, v)` | a hue in turns, a saturation and a value, to a colour in floats |
| `rounded(c)` | the `Rgb` to draw, each channel rounded once |
| `paper(c, phase, period)` | a piece of coloured paper that turns: bright flat, dark on edge |
| `part256(k)` | a part from 0 to 1 in the 256ths that the pen's lights and `between` take |
| `word(rgb)`, `word(r, g, b)`, `color_of(word)` | a colour in one word, in the order of the canvas's bytes, and back |
| `write(q, word)`, `between(a, b, k)` | its three bytes written; two such colours mixed, k in 256ths: for fast loops |
| `gradient({Stop...}, n)` | a table of n colours from stops |
| `gradient_at(stops, v)` | the colour at one place between stops, in floats, without a table |

### The 5 x 7 font

| Function | What it does |
|---|---|
| `text_pixels(x, y, str, sx, sy, put)` | calls `put(x, y)` for each pixel of a text, on any surface |
| `mask_text(...)` | a text into a mask of bytes |
| `text_width(str, ...)` | its width |
| `glyph_index(c)` | the glyph of a character, -1 for none |

## `pen.h`: pixel art

`Pen<W, H>` draws straight on the canvas's bytes, clipped at the edges. An effect names its pen once, at the size of
its display: `using Pen = fx::Pen<192, 64>;`.

| Function | What it draws |
|---|---|
| `put(x, y, c)`, `add(x, y, c, k)`, `mix(x, y, c, k)` | a pixel: replaced, lit by k 256ths of a colour, k 256ths of the way to it |
| `span(left, right, y, c)`, `rect(x, y, w, h, c)` | columns of a row, both included; a rectangle |
| `veil(x, y, w, h, c, k)` | a rectangle over what is there |
| `disc(cx, cy, r, c)`, `ring(cx, cy, r, wide, c, k)` | a disc; a ring of light |
| `glow(cx, cy, r, c, k)`, `glow(cx, cy, r, red, green, blue)` | a spot of light that fades to its edge; negative, a shadow |
| `shadows({{x, y, r}, ...}, c)` | up to 4 soft shadows in one pass, the same pixels as that many negative glows: for the large ones, over a whole scene |
| `draw(drawing, x, y, inks, mirrored)` | a drawing in letters, in its colours |
| `draw_scaled(drawing, x, y, wide, high, inks, mirrored)` | the same stretched to a size |
| `letters(drawing, x, y, upside_down, draw, mirrored)` | calls `draw(pixel, letter, x, y)` for each letter: colours of one's own |
| `text(str, x, y, c, scale)`, `text(str, x, y, c, scale, count, k)` | 3 x 5 letters: digits, capitals, `! ? + - : . , / % $`; the first ones only, over what is there |
| `outlined(str, x, y, c, edge, scale)` | a text with an edge |
| `text_width(str, scale)`, `centred(str, scale)` | its width; its x in the middle of the display |

For loops of one's own: `at(x, y)` (the pixel, `nullptr` outside), `row(y)`, and on a pixel `write`, `light`, `blend`,
`brighten` (the brighter of each channel); `rows_of_disc(cx, cy, r, draw)` calls `draw(y, left, right)` for each row of a
disc.

In `fx::pen`: `ceil`, `floor`, `round` (a float to an `int`, without a branch), `byte(v)` (bounded to 0..255),
`scaled(rgb, k)` and `mixed(a, b, k)` (whole colours, k from 0 to 1), `kFall` (how the light of a spot falls).

For an effect ported line by line from an animation in floats, the same pen takes float coordinates, cut toward zero
(what is not a number is outside), and whole channels, bounded: `set`, `add` (saturating), `max`, `plot` with a `Blend`,
`fill`, `fill_rect`, `line`, `circle`, `fill_circle`, `text` (the 5 x 7 font), `data`. New drawings use the whole pixels
above.

## `frame.h`: soft scenes in floats

`Frame` works over a member `std::vector<float>` of the effect: lights are blended as they are, may add up past 255,
and everything is rounded once, in `out`. Coordinates are rounded to the nearest pixel, colours are `Colorf`. It costs
more than the pen, which rounds every pixel it draws: for pixel art, the pen.

| Function | What it does |
|---|---|
| `put(x, y, c)` | a pixel that is on the display: nothing is checked |
| `fill(top, bottom)` | the whole frame, from a colour toward another |
| `set(x, y, c)`, `mix(x, y, c, a)`, `add(x, y, c, a)` | a pixel replaced, mixed, lit; nothing outside |
| `splat(x, y, c, a)` | a light between pixels, shared between the four around it: a slow spark glides instead of jumping |
| `glow(cx, cy, r, c, a)` | a spot of light that fades to its edge |
| `beam({top, bottom, x0, x1, half0, half1, a0, a1}, c)` | a beam of light from a row to another, its edges soft |
| `draw(drawing, inks, x, y, mirrored)` | a drawing in letters |
| `text(x, y, str, sx, sy, c)` | the 5 x 7 font |
| `out(canvas)` | rounded and bounded, to the canvas |

## `shells.h`: fireworks

A `ShellSky` says where they rise from, where they open and how large. Everything comes from a seed and the time.

| Function | What it draws |
|---|---|
| `shell(frame, sky, seed, number, at)` | a shell that rises, then opens, in one of five kinds; gives the light of its flash |
| `shells(frame, sky, seed, now, slots)` | several launchers, each on a period of its own; gives the light of their flashes |

## `toon.h`: cartoon figures

In `fx::toon`. A figure is described in shapes once a pose (`Toon`), then baked into a picture of a byte a pixel
(`Picture`), which is all that a frame draws. How to keep the bakes few: `PERFORMANCE.md`, item 16.

| Function | What it does |
|---|---|
| `Toon::start(scale)` | a new figure, `scale` pixels a unit |
| `push(x, y, turn, stretch_x, stretch_y)`, `pop()` | what follows is placed, turned and stretched |
| `group(edge)` | the shapes that follow share one outline, over the shapes before |
| `ellipse`, `stroke`, `polygon`, `dot` | the shapes: a stroke tapers, a dot is in whole pixels over all of them |
| `bake(picture)`, `overflowed()` | into the cells that the caller gave; true if a shape had no room |
| `Tones(base, light, dark)` | the flat colour of a shape, lighter where it faces up, darker below |
| `Picture` | its size, its place around (0, 0), its palette, its cells; `whole`: false if they had no room for it |

## `cycles.h`: randomness from the time

A mirror that joins late replays only the last minute, so an effect takes one seed in `start`, and draws everything
from a hash of that seed and of a number that the time gives.

| Function | What it gives |
|---|---|
| `hash32(seed, a, b, c)` | a hash of the seed and of up to three numbers (a particle, its cycle, a draw) |
| `unit(seed, a, b, c)` | the same as a draw in [0, 1) |
| `rng_of(seed, a, b, c)` | a generator for the draws of one particle in one cycle, or of one step |
| `cycle_at(now, period, offset)` | `{index, at}`: the number of a cycle and the time into it |
| `hash_xy(x, y)`, `unit_xy(x, y)` | the hash of a place, without a seed, and the draw of it: the grain of a texture |
| `unit_of(hash)` | any hash as a number in [0, 1) |

## `noise.h`: smooth noise

| Function | What it gives |
|---|---|
| `noise_row(out, count, x, dx, y, draw)` | in floats, a row at once: `draw(column, row)` is one's own, or `fx::unit`, and is called once a cell |
| `NoiseCursor(y, draw).at(x)` | the same noise read at any x along a row |
| `lattice_noise(kind, x, y)` | in whole numbers, 0 to 255, at one place of a lattice that comes back after 64 points |
| `LatticeColumns<W>` | the same for all the columns of a row at once |

Textures painted ahead take the floats, clouds and water read at every step the whole numbers.

## `tour.h`, `stones.h`, `palette.h`

- `place_of(params, option, places)`: the place that an option names, or `kTour`, each in turn. Its schema is
  `registry.tour(...)`.
- `StonePatterns<n>`: textures of 32 x 32, a byte per pixel, painted a few rows a step (`paint_rows_`) so that those of
  the next place are ready in time, then read by `texels(pattern)` and `colors()`.
- `kLegacy[kLegacySize]`: the seven colours of the first Zillominee's multicolour line; `kParty[kPartySize]`: the six of
  confetti, fireworks and spotlights.

## `look.h`: screens and views

- `kWhite`, `kKhaki`, `kDimKhaki`, `kRed`, `kGreen`, `kGaugeEmpty`: the colours of the texts, the marks and the gauges. A
  colour that a single display has stays in its screens.
- `color_line(canvas, y, height, now_ms, px_per_color, ms_per_px)`: the scrolling line of the legacy colours, over the
  whole width; with `x` and a `width` too, over a part of it.
- `page_dots(canvas, x, y, count, current, align)`: the dots of a view that shows items in turn, the current one lit.

## The shared games

The rules only: each display gives its sizes, its colours and its drawing.

- `life.h`: the Game of Life (`Life`), the light and the halo of its cells (`LifeLight`), four palettes;
  `life_patterns.h`: its famous patterns.
- `brick_game.h`: a brick breaker that plays by itself.
- `rock_game.h`: a field of rocks and a ship that plays by itself.
