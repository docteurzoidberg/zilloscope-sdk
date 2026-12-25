"""Unit tests of the options of Megazillo's demo (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Demo(unittest.TestCase):
    CHAPTERS = {"home": ("copper", "scroller", "rotozoom", "solids", "ball", "beads", "twister", "circles"),
                "pc": ("tunnel", "land", "knot", "bump", "dots")}

    def setUp(self):
        self.demo = registry.get(registry.KIND_EFFECT, "demo")

    def test_chapters_of_a_style(self):
        for style, chapters in self.CHAPTERS.items():
            for chapter in ("tour", *chapters):
                with self.subTest(style=style, chapter=chapter):
                    options = {"style": style, "chapter": chapter}
                    self.assertEqual(self.demo.schema(options), options)
        self.assertEqual(self.demo.schema({"chapter": "ball"}), {"chapter": "ball"})  # home is the default

    def test_chapter_of_the_other_style(self):
        for options, style, other in (({"chapter": "land"}, "home", "pc"),
                                      ({"style": "home", "chapter": "dots"}, "home", "pc"),
                                      ({"style": "pc", "chapter": "ball"}, "pc", "home")):
            with self.subTest(options=options):
                message = (f"{options['chapter']} is not a chapter of the style {style} "
                           rf"\(tour, {', '.join(self.CHAPTERS[style])}\): .* style: {other}")
                with self.assertRaisesRegex(cv.Invalid, message):
                    self.demo.schema(options)
        with self.assertRaises(cv.Invalid):
            self.demo.schema({"chapter": "plasma"})

    def test_text(self):
        for value, read in (("Hello, wall!", "Hello, wall!"), ("", ""), (2026, "2026"), ("x" * 255, "x" * 255)):
            with self.subTest(value=value):
                self.assertEqual(self.demo.schema({"text": value}), {"text": read})
        for value in ("x" * 256, ["a", "b"], True):
            with self.subTest(value=value), self.assertRaises(cv.Invalid):
                self.demo.schema({"text": value})


if __name__ == "__main__":
    unittest.main()
