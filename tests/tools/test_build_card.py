"""Unit tests of tools/build_card.py (what build/card/ holds):

    python3 -m unittest discover -s tests/tools
"""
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
        self.wasm.mkdir()
        self.out.mkdir()

    def test_copies_the_modules_of_the_displays(self):
        (self.wasm / "alpha_web.mjs").write_text("alpha", encoding="utf-8")
        (self.wasm / "testbed_web.mjs").write_text("testbed", encoding="utf-8")
        (self.wasm / "gone_web.mjs").write_text("gone", encoding="utf-8")
        self.assertEqual(gather(self.wasm, self.out, ["alpha", "testbed"]), [])
        self.assertEqual(sorted(path.name for path in self.out.iterdir()), ["alpha.js"])
        self.assertEqual((self.out / "alpha.js").read_text(encoding="utf-8"), "alpha")

    def test_removes_what_no_display_serves(self):
        for name in (CARD, "alpha.js", "gone.js", "testbed.js", "notes.txt"):
            (self.out / name).write_text(name, encoding="utf-8")
        (self.out / "sub").mkdir()
        self.assertEqual(gather(self.wasm, self.out, ["alpha", "testbed"]), ["gone.js", "notes.txt", "testbed.js"])
        self.assertEqual(sorted(path.name for path in self.out.iterdir()), ["alpha.js", "sub", CARD])
        self.assertEqual((self.out / "alpha.js").read_text(encoding="utf-8"), "alpha.js")


if __name__ == "__main__":
    unittest.main()
