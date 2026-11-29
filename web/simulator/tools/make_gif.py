#!/usr/bin/env python3
"""Renders frames recorded by record.ts as an animated LED display image, GIF or WebP by the output's extension, with
the display's LED look: the same rendering as
the simulator page and the card (web/common/display.ts): the window of each LED in the separation grid (square or
round, its size), the colour of an unlit cell, the glow around the lit LEDs and the smoked acrylic over the whole.

Usage: make_gif.py FRAMES.bin OUTPUT.gif|OUTPUT.webp [--cell 12] [--look JSON] [--still SECONDS OUTPUT.png]
                   [--loop-blend SECONDS] [--frame] [--max-mb 8]
GIF (255 colours per frame) for Discord and chats; WebP (full colour, lossy, a few times smaller) for the
documentation site.
The look is the resolved LedLook of display.ts (resolveLook): --look, else FRAMES.bin.json written by record.ts
(the project's look), else the "panel" preset. --still also writes the frame shown at SECONDS as a PNG image.
Above --max-mb, the LEDs are drawn one pixel smaller until the file fits (Discord: 10 MB without Nitro).
"""
import argparse
import json
import os
import struct

from PIL import Image, ImageChops, ImageDraw, ImageFilter

# display.ts, LED_PRESETS.panel
PANEL = {"shape": "square", "size": 0.75, "grid": "#000000", "surface": "#000000", "glow": 0.45, "smoke": 0.22}
SUPERSAMPLE = 4  # anti-aliased LED windows
WEBP_QUALITY = 90


def hex_rgb(text: str) -> tuple:
    text = text.lstrip("#")
    return tuple(int(text[i:i + 2], 16) for i in (0, 2, 4))


class Renderer:
    """display.ts LedDisplay.draw, for one size of LED cell"""

    def __init__(self, width: int, height: int, cell: int, look: dict):
        self.width, self.height, self.cell, self.look = width, height, cell, look
        size = (width * cell, height * cell)
        self.surface = Image.new("RGB", size, hex_rgb(look["surface"]))
        self.grid = Image.new("RGB", size, hex_rgb(look["grid"]))
        self.window = self.window_tile(size)
        self.smoke = None
        if look["smoke"] > 0:
            self.smoke = (Image.new("RGB", size, (8, 8, 6)), Image.new("L", size, round(255 * look["smoke"])),
                          self.sheen(size, look["smoke"] / 0.22))

    def window_tile(self, size) -> Image.Image:
        """The LED windows of the whole display, 255 where the light shows through the grid"""
        big = self.cell * SUPERSAMPLE
        side = self.look["size"] * big
        offset = (big - side) / 2
        cell = Image.new("L", (big, big), 0)
        box = (offset, offset, offset + side - 1, offset + side - 1)
        if self.look["shape"] == "round":
            ImageDraw.Draw(cell).ellipse(box, fill=255)
        else:
            ImageDraw.Draw(cell).rounded_rectangle(box, radius=side * 0.12, fill=255)
        cell = cell.resize((self.cell, self.cell), Image.BOX)
        tile = Image.new("L", size)
        for y in range(self.height):
            for x in range(self.width):
                tile.paste(cell, (x * self.cell, y * self.cell))
        return tile

    @staticmethod
    def sheen(size, strength: float) -> Image.Image:
        """Faint white diagonal sheen of the smoked acrylic: its opacity along the diagonal, as display.ts"""
        w, h = size
        stops = [(0.0, 0.05 * strength), (0.45, 0.0), (1.0, 0.02 * strength)]

        def alpha(t: float) -> int:
            for (t0, a0), (t1, a1) in zip(stops, stops[1:]):
                if t <= t1:
                    return round(255 * (a0 + (a1 - a0) * (t - t0) / (t1 - t0)))
            return round(255 * stops[-1][1])

        norm = w * w + h * h
        mask = Image.new("L", size)
        mask.putdata([alpha((x * w + y * h) / norm) for y in range(h) for x in range(w)])
        return mask

    def draw(self, frame: Image.Image) -> Image.Image:
        size = self.surface.size
        # Unlit cells show the surface; a lit LED adds its light to it; the grid hides all but the windows.
        lit = ImageChops.add(self.surface, frame.resize(size, Image.NEAREST))
        out = Image.composite(lit, self.grid, self.window)
        if self.look["glow"] > 0:
            glow = frame.resize(size, Image.BILINEAR).filter(ImageFilter.GaussianBlur(self.cell * 0.6))
            out = ImageChops.add(out, glow.point(lambda v: round(v * self.look["glow"])))
        if self.smoke:
            colour, opacity, sheen = self.smoke
            out = Image.composite(colour, out, opacity)
            out = Image.composite(Image.new("RGB", size, (255, 255, 255)), out, sheen)
        return out


def framed(image: Image.Image, cell: int) -> Image.Image:
    """The khaki enclosure border around the display"""
    border = cell * 3
    out = Image.new("RGB", (image.width + 2 * border, image.height + 2 * border), (58, 64, 38))
    ImageDraw.Draw(out).rectangle((border // 2, border // 2, out.width - border // 2 - 1,
                                   out.height - border // 2 - 1), fill=(8, 8, 6))
    out.paste(image, (border, border))
    return out


def read_frames(path: str, loop_blend: float = 0):
    data = open(path, "rb").read()
    w, h, fps = struct.unpack_from("<III", data, 0)
    size = w * h * 3
    count = (len(data) - 12) // size
    frames = [Image.frombytes("RGB", (w, h), data[12 + i * size: 12 + (i + 1) * size]) for i in range(count)]
    return w, h, fps, seamless(frames, round(loop_blend * fps))


def seamless(frames: list, blend: int) -> list:
    """A loop without a jump: the last `blend` frames are faded into the first ones, so that the last frame shown
    is followed by what the display drew next. The loop is `blend` frames shorter than the recording."""
    if blend <= 0:
        return frames
    if blend * 2 > len(frames):
        raise SystemExit(f"--loop-blend: {blend} frames is more than half of the {len(frames)} recorded")
    length = len(frames) - blend
    head = [Image.blend(frames[length + i], frames[i], i / blend) for i in range(blend)]
    return head + frames[blend:length]


def read_look(options) -> dict:
    if options.look:
        return {**PANEL, **json.loads(options.look)}
    sidecar = options.frames + ".json"
    if os.path.exists(sidecar):
        return {**PANEL, **json.load(open(sidecar, encoding="utf-8")).get("look", {})}
    return dict(PANEL)


def build(options, look: dict, cell: int) -> None:
    w, h, fps, frames = read_frames(options.frames, options.loop_blend)
    renderer = Renderer(w, h, cell, look)
    webp = options.output.lower().endswith(".webp")
    images = []
    for frame in frames:
        image = renderer.draw(frame)
        if options.frame:
            image = framed(image, cell)
        images.append(image if webp else
                      image.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))
    if webp:
        images[0].save(options.output, save_all=True, append_images=images[1:], duration=round(1000 / fps), loop=0,
                       quality=WEBP_QUALITY, method=4)
    else:
        images[0].save(options.output, save_all=True, append_images=images[1:], duration=round(1000 / fps), loop=0,
                       optimize=True, disposal=1)
    print(f"  {len(frames)} frames, {images[0].width}x{images[0].height}")


def still(options, look: dict, cell: int) -> None:
    seconds, output = options.still
    w, h, fps, frames = read_frames(options.frames, options.loop_blend)
    index = min(len(frames) - 1, max(0, round(float(seconds) * fps)))
    image = Renderer(w, h, cell, look).draw(frames[index])
    if options.frame:
        image = framed(image, cell)
    image.save(output, optimize=True)
    print(f"{output}: frame {index}, {image.width}x{image.height}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("frames")
    parser.add_argument("output")
    parser.add_argument("--cell", type=int, default=12, help="pixels per LED")
    parser.add_argument("--look", help="LED look, JSON (display.ts LedLook)")
    parser.add_argument("--loop-blend", type=float, default=0, metavar="SECONDS",
                        help="a seamless loop: fade the recording's last SECONDS into its start")
    parser.add_argument("--still", nargs=2, metavar=("SECONDS", "PNG"), help="also write this frame as a PNG")
    parser.add_argument("--frame", action="store_true", help="draw the khaki enclosure border")
    parser.add_argument("--max-mb", type=float, default=8.0, help="largest file size, MB")
    options = parser.parse_args()
    look = read_look(options)
    cell = options.cell
    while True:
        build(options, look, cell)
        size = os.path.getsize(options.output) / 1e6
        if size <= options.max_mb or cell <= 2:
            print(f"{options.output}: {size:.1f} MB, {cell} px per LED")
            break
        cell -= 1
    if options.still:
        still(options, look, cell)


if __name__ == "__main__":
    main()
