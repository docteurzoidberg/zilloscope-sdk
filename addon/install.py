#!/usr/bin/env python3
"""Copies the add-on (built by build.sh) to Home Assistant's /addons/zilloscope_cast/, with the copy method of
ZS_HA_COPY (see tools/zstool/ha.py). Only zilloscope_cast/ goes: never the Rust sources nor target/. Then, in Home
Assistant: install it the first time, or update / rebuild it. With ZS_HA_COPY=manual, nothing is copied and the
script says which files go where.

    addon/install.py"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))

import zstool  # noqa: E402
from zstool.ha import DOC_ADDON, Folder, copier  # noqa: E402

HERE = Path(__file__).resolve().parent / "zilloscope_cast"
FILES = ["config.yaml", "Dockerfile", "run.sh", "DOCS.md", "translations/en.yaml", "translations/fr.yaml",
         "bin/zilloscope-relay", "bin/zilloscope-cast"]
FOLDER = Folder("addons", "zilloscope_cast")


def main(argv) -> None:
    zstool.start(sys.argv)
    if argv:
        raise SystemExit("usage: install.py")
    for name in FILES:
        if not (HERE / name).exists():
            raise SystemExit(f"missing {name} (run build.sh first)")
    method = copier()
    if not method.automatic:
        for name in FILES:
            print(f"  addon/zilloscope_cast/{name}")
        print(f"manual copy (ZS_HA_COPY=manual): copy these files to {method.where(FOLDER)} on Home Assistant, "
              f"keeping their folders, then install or update the add-on: see {DOC_ADDON}")
        return
    method.put(FOLDER, HERE, FILES)
    for name, size in method.listing(FOLDER):
        print(f"  {name}  {size} bytes")
    print(f"copied to {method.where(FOLDER)}")


if __name__ == "__main__":
    main(sys.argv[1:])
