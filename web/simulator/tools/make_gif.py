#!/usr/bin/env python3
"""Renders frames recorded by tools/record.ts as an LED display GIF (round LEDs, black grid, soft glow), small
enough for Discord (< 10 MB).

Usage: make_gif.py FRAMES.bin OUTPUT.gif [--cell 5] [--frame] [--max-mb 8]
Above --max-mb, the LEDs are drawn one pixel smaller until the file fits (Discord: 10 MB without Nitro).
"""
import argparse
import struct

from PIL import Image, ImageChops, ImageDraw, ImageFilter


def led_mask(cell: int) -> Image.Image:
    """One LED cell: a rounded light window inside the black honeycomb wall."""
    mask = Image.new("L", (cell, cell), 0)
    inset = max(1, cell // 5)
    ImageDraw.Draw(mask).ellipse((inset - 1, inset - 1, cell - inset, cell - inset), fill=255)
    return mask


def render(frame: Image.Image, cell: int, mask_tile: Image.Image, border: int) -> Image.Image:
    w, h = frame.size
    big = frame.resize((w * cell, h * cell), Image.NEAREST)
    leds = ImageChops.multiply(big, mask_tile)
    glow = big.filter(ImageFilter.GaussianBlur(cell * 0.9)).point(lambda v: int(v * 0.35))
    out = ImageChops.add(leds, glow)
    if border:
        framed = Image.new("RGB", (out.width + 2 * border, out.height + 2 * border), (58, 64, 38))
        ImageDraw.Draw(framed).rectangle((border // 2, border // 2, framed.width - border // 2 - 1,
                                          framed.height - border // 2 - 1), fill=(8, 8, 6))
        framed.paste(out, (border, border))
        out = framed
    return out


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("frames")
    parser.add_argument("output")
    parser.add_argument("--cell", type=int, default=4, help="pixels per LED")
    parser.add_argument("--frame", action="store_true", help="draw the khaki enclosure border")
    parser.add_argument("--max-mb", type=float, default=8.0, help="largest file size, MB")
    options = parser.parse_args()
    import os
    cell = options.cell
    while True:
        build(options, cell)
        size = os.path.getsize(options.output) / 1e6
        if size <= options.max_mb or cell <= 2:
            print(f"{options.output}: {size:.1f} MB, {cell} px per LED")
            return
        cell -= 1


def build(options, cell: int) -> None:

    data = open(options.frames, "rb").read()
    w, h, fps = struct.unpack_from("<III", data, 0)
    size = w * h * 3
    count = (len(data) - 12) // size
    mask = led_mask(cell).convert("RGB")
    tile = Image.new("RGB", (w * cell, h * cell))
    for y in range(h):
        for x in range(w):
            tile.paste(mask, (x * cell, y * cell))
    border = cell * 3 if options.frame else 0
    images = []
    for i in range(count):
        frame = Image.frombytes("RGB", (w, h), data[12 + i * size: 12 + (i + 1) * size])
        images.append(render(frame, cell, tile, border).quantize(colors=128, method=Image.Quantize.MEDIANCUT,
                                                                 dither=Image.Dither.NONE))
    images[0].save(options.output, save_all=True, append_images=images[1:], duration=round(1000 / fps), loop=0,
                   optimize=True, disposal=1)
    print(f"  {count} frames, {images[0].width}x{images[0].height}")


if __name__ == "__main__":
    main()
