"""Unit tests of tools/deploy_card.py (what goes to Home Assistant, in which order, what leaves it):

    python3 -m unittest discover -s tests/tools
"""
import contextlib
import io
import sys
import unittest
from pathlib import Path

from helpers import FakeHome, temporary_folder

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

from build_card import CARD  # noqa: E402
import deploy_card  # noqa: E402

WWW = "www/zilloscope/"
FILES = [CARD, "alpha.js", "assets/waves-00000002", "beta.js"]


class Deploy(unittest.TestCase):
    def setUp(self):
        self.out = Path(temporary_folder())
        (self.out / "assets").mkdir()
        for name in FILES:
            (self.out / name).write_text(name, encoding="utf-8")

    def deploy(self, home, every=True, dry=False):
        text = io.StringIO()
        with contextlib.redirect_stdout(text):
            deploy_card.deploy(home, self.out, FILES, every, dry)
        return text.getvalue()

    def home(self, **more):
        return FakeHome({WWW + CARD: b"old", WWW + "beta.js": b"beta.js", WWW + "assets/waves-00000001": b"old",
                         WWW + "assets/notes.txt": b"the user's", WWW + "waves-00000001": b"the user's", **more})

    def test_nothing_there_yet(self):
        home = FakeHome()
        self.deploy(home)
        self.assertEqual(home.put_calls, [["assets/waves-00000002", "alpha.js", "beta.js", CARD]])
        self.assertEqual(home.removed, [])

    def test_the_packs_first_the_card_last_then_the_unused_packs_removed(self):
        home = self.home()
        text = self.deploy(home)
        self.assertEqual(home.put_calls, [["assets/waves-00000002", "alpha.js", CARD]])
        self.assertEqual(home.removed, ["assets/waves-00000001"], "the packs of its folder alone")
        self.assertIn("raise the version", text)

    def test_some_displays_only_or_a_dry_run_remove_nothing(self):
        home = self.home()
        self.deploy(home, every=False)
        self.assertEqual(home.removed, [])
        home = self.home()
        text = self.deploy(home, dry=True)
        self.assertEqual((home.put_calls, home.removed), ([], []))
        self.assertIn("assets/waves-00000001: no module asks for it any more", text)

    def test_only_an_unused_pack(self):
        home = FakeHome({WWW + name: name.encode() for name in FILES} | {WWW + "assets/gone-0000abcd": b"x"})
        self.deploy(home)
        self.assertEqual((home.put_calls, home.removed), ([], ["assets/gone-0000abcd"]))


if __name__ == "__main__":
    unittest.main()
