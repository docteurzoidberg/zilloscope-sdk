#!/usr/bin/env python3
"""Deploys the card to Home Assistant: builds the mirror modules of the displays (tools/build_wasm.py <project> web),
the card (npm run card in web/), then copies to /config/www/zilloscope/ only the files whose content differs from
Home Assistant's. The copy method is ZS_HA_COPY (see zstool.ha); with manual, nothing is copied and the script says
which files go where.

    tools/deploy_card.py [--dry-run] [--no-build] [project...]   (default: every display but testbed)

A mirror module (<project>.js) needs nothing more: the card loads it as <project>.js?v=<fingerprint>, and the
fingerprint changes with the YAML and with the drawing code (registry.code_digest). The card itself
(zilloscope-card.js) is a dashboard resource, /local/zilloscope/zilloscope-card.js?v=<n>: when it changed, the
script says so, and its version must be raised in Home Assistant (skill card-deploy), else browsers keep the old one."""
import json
import sys

import zstool
import zstool.env
from zstool import ROOT, toolchain
from zstool.displays import TESTBED, displays
from zstool.ha import DOC_CARD, Folder, copier
from zstool.locate import cache_dir
from zstool.run import logged, tail

USAGE = "usage: deploy_card.py [--dry-run] [--no-build] [project...]"
CARD = "zilloscope-card.js"
FOLDER = Folder("config", "www/zilloscope")


def parse(argv, known) -> tuple:
    """(dry, build, projects) from the arguments; no project: every display but testbed."""
    dry, build, projects = False, True, []
    for argument in argv:
        if argument == "--dry-run":
            dry = True
        elif argument == "--no-build":
            build = False
        elif argument.startswith("-"):
            raise SystemExit(USAGE)
        else:
            projects.append(argument)
    if TESTBED in projects:
        raise SystemExit("testbed never goes to Home Assistant")
    return dry, build, projects or [name for name in known if name != TESTBED]


def main(argv) -> None:
    zstool.start(sys.argv, host=True)
    dry, build, projects = parse(argv, displays())
    method = copier()
    out = ROOT / "build" / "card"

    if build:
        log, card_log = cache_dir() / "deploy-card.log", cache_dir() / "deploy-card.card.log"
        card_log.unlink(missing_ok=True)  # a previous run's: never shown for this one's failure
        card = toolchain.command([toolchain.tool("npm"), "run", "card"], ROOT / "web")
        failed = None
        if not logged([sys.executable, ROOT / "tools" / "build_wasm.py", *projects, "web"], log):
            failed = log
        elif not logged(card, card_log, cwd=ROOT / "web"):
            failed = card_log
        if failed:
            print(tail(failed, 30), file=sys.stderr)
            raise SystemExit(f"build failed (log: {failed})")

    files = [CARD]
    for project in projects:
        if not (out / f"{project}.js").is_file():
            raise SystemExit(f"no build/card/{project}.js (build it first)")
        files.append(f"{project}.js")

    if not method.automatic:
        for f in files:
            print(f"  build/card/{f}")
        fingerprints(projects)
        print(f"manual copy (ZS_HA_COPY=manual): copy these files to {method.where(FOLDER)} on Home Assistant, "
              f"then raise the version of the dashboard resource of {CARD} (?v=) if it changed: see {DOC_CARD}")
        return

    # The SHA-256 of each file on Home Assistant (None when absent), then the copy of the ones that differ.
    remote = method.hashes(FOLDER, files)
    changed = []
    for f in files:
        local = zstool.ha.sha256((out / f).read_bytes())
        if local == remote.get(f):
            print(f"  {f}: unchanged")
        else:
            print(f"  {f}: absent from Home Assistant" if remote.get(f) is None else f"  {f}: changed")
            changed.append(f)
    fingerprints(projects)
    if not changed:
        print("nothing to copy")
        return
    if dry:
        print("dry run: nothing copied")
        return
    # The modules first: the new card expects them; a copy cut halfway leaves the old card with the old modules.
    changed.sort(key=lambda f: f == CARD)
    method.put(FOLDER, out, changed)
    print(f"copied to {method.where(FOLDER)}: {' '.join(changed)}")
    if CARD in changed:
        how = ("tools/ha_api.py card-resource --bump" if zstool.env.get("ZS_HA_TOKEN")
               else f"by hand in Home Assistant, see {DOC_CARD}")
        print(f"{CARD} changed: raise the version of its dashboard resource (?v=): {how}")


def fingerprints(projects) -> None:
    for project in projects:
        path = ROOT / "build" / "generated" / project / "config.json"
        if not path.is_file():
            raise SystemExit(f"no {path.relative_to(ROOT)}: build first (without --no-build)")
        config = json.loads(path.read_text(encoding="utf-8"))
        print(f"  {project}.js: fingerprint {config['fingerprint']}")


if __name__ == "__main__":
    main(sys.argv[1:])
