"""Unit tests of tools/build_card.py (what build/card/ holds):

    python3 -m unittest discover -s tests/tools
"""
import json
import sys
import unittest
from pathlib import Path

from helpers import temporary_folder

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

from build_card import CARD, gather  # noqa: E402


class Gather(unittest.TestCase):
    def setUp(self):
        root = Path(temporary_folder())
        self.wasm, self.out = root / "wasm", root / "card"
        self.generated = root / "generated"
        self.wasm.mkdir()
        self.out.mkdir()

    def test_copies_the_modules_of_the_displays(self):
        (self.wasm / "alpha_web.mjs").write_text("alpha", encoding="utf-8")
        (self.wasm / "testbed_web.mjs").write_text("testbed", encoding="utf-8")
        (self.wasm / "gone_web.mjs").write_text("gone", encoding="utf-8")
        self.assertEqual(gather(self.wasm, self.generated, self.out, ["alpha", "testbed"]), [])
        self.assertEqual(sorted(path.name for path in self.out.iterdir()), ["alpha.js"])
        self.assertEqual((self.out / "alpha.js").read_text(encoding="utf-8"), "alpha")

    def test_removes_what_no_display_serves(self):
        for name in (CARD, "alpha.js", "gone.js", "testbed.js", "notes.txt"):
            (self.out / name).write_text(name, encoding="utf-8")
        (self.out / "sub").mkdir()
        self.assertEqual(gather(self.wasm, self.generated, self.out, ["alpha", "testbed"]), ["gone.js", "notes.txt", "testbed.js"])
        self.assertEqual(sorted(path.name for path in self.out.iterdir()), ["alpha.js", "sub", CARD])
        self.assertEqual((self.out / "alpha.js").read_text(encoding="utf-8"), "alpha.js")


    def config(self, project, *names):
        folder = self.generated / project / "assets"
        folder.mkdir(parents=True, exist_ok=True)
        for name in names:
            (folder / f"{name}.zsp").write_text(name, encoding="utf-8")
        (self.generated / project / "config.json").write_text(json.dumps(
            {"assets": [dict(zip(("name", "digest"), name.rsplit("-", 1))) for name in names]}), encoding="utf-8")

    def test_the_packs_of_assets_of_the_displays(self):
        self.config("alpha", "waves-0000abcd")
        self.config("beta", "stars-00000001", "waves-0000abcd")
        self.config("testbed", "mosaic-00000002")
        self.assertEqual(gather(self.wasm, self.generated, self.out, ["alpha", "beta", "testbed"]), [])
        self.assertEqual(sorted(path.name for path in (self.out / "assets").iterdir()), ["stars-00000001", "waves-0000abcd"])
        self.assertEqual((self.out / "assets" / "waves-0000abcd").read_text(encoding="utf-8"), "waves-0000abcd")
        self.config("alpha", "waves-0000abce")  # another content
        self.config("beta")
        self.assertEqual(gather(self.wasm, self.generated, self.out, ["alpha", "beta"]),
                         ["assets/stars-00000001", "assets/waves-0000abcd"])


if __name__ == "__main__":
    unittest.main()
