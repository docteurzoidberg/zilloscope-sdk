#!/usr/bin/env python3
"""Brings a display's memory card the packs of assets its firmware expects there (`assets: sd` on an effect's line), over
the network: asks the display which ones it has not, sends them, each read back by the display before it serves. To run
after a firmware update, or with a new card; a display that lacks nothing is left as it is.

    tools/sd_assets.py <address> [--dry-run] [--check] [--remove-old] [--wait SECONDS] [--from FOLDER]

<address>: the display's web page (megazillo.local, 192.0.2.5), or a simulator's (localhost:<web_port>)
--dry-run      says what is missing, sends nothing
--check        the packs that are there are read again by the display too, and sent again when they are damaged
--remove-old   removes the packs of other versions, which are only listed otherwise; an older firmware would miss them
--wait         for a display that restarts: waits for its page and its card, so long at most
--from         another folder to look for the packs in; they are those of the repository's components, else those a
               build wrote (the firmware's card/ folder)

Nothing else of the card is read or changed. Exit code 1 when a pack is still missing."""
import argparse
import importlib.util
import sys
import time
from pathlib import Path

import zstool
from zstool import ROOT
from zstool.card_files import CUT, CardError, CardFiles

REASONS = {
    "no_card": "the display has no memory card in (or it is being read: --wait 30)",
    "no_card_files": "the display's firmware has no memory card's files (the sd capability, a recent enough core)",
    "not_a_call": "the display's firmware does not know this call: an older core",
    "password": "the display's page asks for a password, which this tool does not have",
    "no_room": "no room left on the card",
    "damaged": "what the display read back is not what was sent: try again, then doubt the card",
}


def load_assets():
    """components/zilloscope/assets.py alone: its package imports ESPHome."""
    spec = importlib.util.spec_from_file_location("zs_assets", ROOT / "components/zilloscope/assets.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def candidates(root: Path, folder=None) -> list:
    """Every pack's file this machine has: a given folder's, the components', those of the builds."""
    found = sorted(Path(folder).rglob("*.zsp")) if folder else []
    for pattern in ("projects/*/esphome/components/**/*.zsp", "components/**/*.zsp", "tests/esphome/components/**/*.zsp",
                    "build/esphome/build/*/card/zilloscope/assets/*.zsp", "build/generated/*/assets/*.zsp"):
        found += sorted(root.glob(pattern))
    return found


def find_pack(pack: dict, files: list, assets):
    """The bytes of the very pack the display expects (its name, its digest, its size), or None."""
    for path in files:
        if path.stem.split("-")[0] != pack["name"] or path.stat().st_size != pack["size"]:
            continue
        try:
            file = assets.load(path)
        except assets.AssetError:
            continue
        if (file.name, file.digest) == (pack["name"], pack["digest"]):
            return file.data
    return None


def expected(card: CardFiles, wait: float) -> tuple:
    """What the display expects and has; asked again for `wait` seconds while it has no page or no card."""
    end = time.monotonic() + wait
    while True:
        try:
            return card.packs()
        except (CardError, *CUT) as error:
            passing = not isinstance(error, CardError) or error.result in ("no_card", "busy", "no_answer")
            if not passing or time.monotonic() >= end:
                raise
            time.sleep(min(card.pause, max(0, end - time.monotonic())))


def kilobytes(size: int) -> str:
    return f"{size / 1024:.0f} KB"


def send(card: CardFiles, pack: dict, data: bytes) -> None:
    live = sys.stdout.isatty()
    start = time.monotonic()

    def progress(done, size):
        if live:
            print(f"\r  {pack['name']}: {100 * done // max(size, 1)} %", end="", flush=True)

    try:
        card.send_pack(pack, data, progress)
    finally:
        if live:
            print("\r", end="")
    print(f"  {pack['name']}: sent and read back, {kilobytes(len(data))} in {time.monotonic() - start:.0f} s")


def bring(card: CardFiles, files: list, assets, dry=False, check=False, remove_old=False, wait=0.0) -> bool:
    """True when the display has all it expects (or, dry, had it already)."""
    packs, others = expected(card, wait)
    if not packs:
        print("no pack expected on the card: no effect of this firmware says `assets: sd`")
    complete = True
    for pack in packs:
        why = "missing"
        if pack["there"]:
            try:
                if check:
                    card.check(pack["path"])
                print(f"  {pack['name']}: there" + (", read and good" if check else ""))
                continue
            except CardError as error:
                if error.result != "damaged":
                    raise
                why = "damaged"
        data = find_pack(pack, files, assets)
        if data is None:
            complete = False
            print(f"  {pack['name']}: {why}, and version {pack['digest']} is not on this machine: take the repository's "
                  "version the firmware was compiled from, or --from its card/ folder")
        elif dry:
            complete = False
            print(f"  {pack['name']}: {why}, {kilobytes(len(data))} to send")
        else:
            send(card, pack, data)
    for other in others:
        name = other["path"].rsplit("/", 1)[-1]
        # The former versions stay until the new ones are there
        if remove_old and not dry and complete:
            card.remove(other["path"])
            print(f"  {name}: removed, of no more use")
        else:
            print(f"  {name}: of no more use, {kilobytes(other['size'])} (--remove-old)")
    return complete


def main(argv) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("address")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--remove-old", action="store_true")
    parser.add_argument("--wait", type=float, default=0, metavar="SECONDS")
    parser.add_argument("--from", dest="folder", metavar="FOLDER")
    options = parser.parse_args(argv)
    if options.folder and not Path(options.folder).is_dir():
        raise SystemExit(f"{options.folder}: no such folder")
    card = CardFiles(options.address)
    try:
        complete = bring(card, candidates(ROOT, options.folder), load_assets(), options.dry_run,
                         options.check, options.remove_old, options.wait)
    except CardError as error:
        raise SystemExit(f"{options.address}: {REASONS.get(error.result, error.result)}") from None
    except CUT as error:
        raise SystemExit(f"{options.address}: no answer ({error})") from None
    finally:
        card.close()
    print("OK" if complete else "FAILED: packs missing" if not options.dry_run else "packs missing")
    return 0 if complete else 1


if __name__ == "__main__":
    zstool.start(sys.argv, host=True)
    sys.exit(main(sys.argv[1:]))
