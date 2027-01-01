#!/usr/bin/env python3
"""Writes ../mosaic.zsp, the pack of assets of the mosaic effect (mosaic.h reads it): its pictures, 8 x 8 cells of one
digit each, an index in its colours.

    python3 tests/esphome/components/zilloscope_test_effect_mosaic/art/make_assets.py
"""
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[4] / "components" / "zilloscope"))

import assets  # noqa: E402

FILE = HERE.parent / "mosaic.zsp"
COLORS = (0x000000, 0x203060, 0xFF9000, 0xE0F0FF)
PICTURES = (
    ("11111111", "10000001", "10222201", "10233201", "10233201", "10222201", "10000001", "11111111"),
    ("00011000", "00122100", "01233210", "12300321", "12300321", "01233210", "00122100", "00011000"),
    ("30000003", "03000030", "00322300", "00211200", "00211200", "00322300", "03000030", "30000003"),
)


def pack():
    return assets.write("mosaic", {
        "colors": struct.pack(f"<{len(COLORS)}I", *COLORS),
        "pictures": bytes(int(cell) for picture in PICTURES for row in picture for cell in row),
    })


if __name__ == "__main__":
    FILE.write_bytes(pack())
    print(f"{FILE}: {FILE.stat().st_size} bytes")
