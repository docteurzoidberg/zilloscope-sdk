#!/usr/bin/env python3
"""Gathers what Home Assistant serves under /local/zilloscope/ in build/card/: the card (zilloscope-card.js, built by
`npm run card` in web/, which then runs this script) and the mirror module of every display built to WebAssembly
(<project>.js, from build/wasm/<project>_web.mjs, one file with its WebAssembly inlined), and in assets/ the packs of
assets the modules ask for (<name>-<digest>, from build/generated/<project>/). Any other file is removed from
build/card/ and its assets/, such as the module of a renamed or deleted project, so that the folder holds only what HA
should serve. Copy the folder to /config/www/zilloscope/.

    tools/build_card.py"""
import json
import shutil
import sys
from pathlib import Path

import zstool
from zstool import ROOT
from zstool.displays import TESTBED, displays

CARD = "zilloscope-card.js"
ASSETS = "assets"


def packs(generated: Path, project: str) -> dict:
    """The packs of assets of a project, by their name in assets/ (components/zilloscope/asset_loader.h,
    asset_file_name): the files tools/gen_config.py wrote."""
    config = generated / project / "config.json"
    if not config.is_file():
        return {}
    names = [f"{pack['name']}-{pack['digest']}" for pack in json.loads(config.read_text(encoding="utf-8")).get("assets", [])]
    return {name: generated / project / "assets" / f"{name}.zsp" for name in names}


def gather(wasm: Path, generated: Path, out: Path, projects) -> list:
    """Copies the mirror module of each project built in wasm/ to out/<project>.js, and its packs of
    assets to out/assets/, then removes every other file of both but the card; the names of the removed files."""
    keep = {CARD}
    for project in projects:
        if project == TESTBED:  # the core's test display: never on Home Assistant
            continue
        keep.add(f"{project}.js")
        module = wasm / f"{project}_web.mjs"
        if module.is_file():
            shutil.copyfile(module, out / f"{project}.js")
        for name, file in packs(generated, project).items():
            keep.add(f"{ASSETS}/{name}")
            (out / ASSETS).mkdir(exist_ok=True)
            shutil.copyfile(file, out / ASSETS / name)
    removed = []
    for name in files(out):
        if name not in keep:
            (out / name).unlink()
            removed.append(name)
    return removed


def files(out: Path) -> list:
    """The files of out/ and of its assets/, by their path in out/."""
    return sorted(path.relative_to(out).as_posix() for folder in (out, out / ASSETS) if folder.is_dir()
                  for path in folder.iterdir() if path.is_file())


def main() -> None:
    zstool.start(sys.argv)
    out = ROOT / "build" / "card"
    out.mkdir(parents=True, exist_ok=True)
    for name in gather(ROOT / "build" / "wasm", ROOT / "build" / "generated", out, displays()):
        print(f"{name}  removed (served by no display)")
    for name in files(out):
        print(f"{name}  {(out / name).stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
