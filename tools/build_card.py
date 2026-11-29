#!/usr/bin/env python3
"""Gathers what Home Assistant serves under /local/zilloscope/ in build/card/: the card (zilloscope-card.js, built by
`npm run card` in web/, which then runs this script) and the mirror module of every display built to WebAssembly
(<project>.js, from build/wasm/<project>_web.mjs, one file with its WebAssembly inlined). Copy the folder to
/config/www/zilloscope/.

    tools/build_card.py"""
import shutil
import sys

from zstool import ROOT, toolchain
from zstool.displays import TESTBED


def main() -> None:
    toolchain.maybe_reexec(sys.argv)
    out = ROOT / "build" / "card"
    out.mkdir(parents=True, exist_ok=True)
    for module in sorted((ROOT / "build" / "wasm").glob("*_web.mjs")):
        project = module.name.removesuffix("_web.mjs")
        if project == TESTBED:  # the core's test display: never on Home Assistant
            continue
        shutil.copyfile(module, out / f"{project}.js")
    for file in sorted(path for path in out.iterdir() if path.is_file()):
        print(f"{file.name}  {file.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
