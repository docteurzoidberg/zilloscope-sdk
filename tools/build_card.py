#!/usr/bin/env python3
"""Gathers what Home Assistant serves under /local/zilloscope/ in build/card/: the card (zilloscope-card.js, built by
`npm run card` in web/, which then runs this script) and the mirror module of every display built to WebAssembly
(<project>.js, from build/wasm/<project>_web.mjs, one file with its WebAssembly inlined). Any other file is removed
from build/card/, such as the module of a renamed or deleted project, so that the folder holds only what HA should
serve. Copy the folder to /config/www/zilloscope/.

    tools/build_card.py"""
import shutil
import sys
from pathlib import Path

import zstool
from zstool import ROOT
from zstool.displays import TESTBED, displays

CARD = "zilloscope-card.js"


def gather(wasm: Path, out: Path, projects) -> list:
    """Copies the mirror module of each project built in wasm/ to out/<project>.js, then removes every other file of
    out/ but the card; the names of the removed files."""
    keep = {CARD}
    for project in projects:
        if project == TESTBED:  # the core's test display: never on Home Assistant
            continue
        keep.add(f"{project}.js")
        module = wasm / f"{project}_web.mjs"
        if module.is_file():
            shutil.copyfile(module, out / f"{project}.js")
    removed = []
    for file in sorted(path for path in out.iterdir() if path.is_file() and path.name not in keep):
        file.unlink()
        removed.append(file.name)
    return removed


def main() -> None:
    zstool.start(sys.argv)
    out = ROOT / "build" / "card"
    out.mkdir(parents=True, exist_ok=True)
    for name in gather(ROOT / "build" / "wasm", out, displays()):
        print(f"{name}  removed (served by no display)")
    for file in sorted(path for path in out.iterdir() if path.is_file()):
        print(f"{file.name}  {file.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
