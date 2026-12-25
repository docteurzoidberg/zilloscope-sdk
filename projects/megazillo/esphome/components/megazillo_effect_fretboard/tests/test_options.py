"""Unit tests of the options of Megazillo's fretboard (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[4] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Fretboard(unittest.TestCase):
    def setUp(self):
        self.fretboard = registry.get(registry.KIND_EFFECT, "fretboard")

    def test_options(self):
        """Every value of an option; none is needed: the C++ has the defaults."""
        self.assertEqual(self.fretboard.schema({}), {})
        for option, values in (("orientation", ("vertical", "horizontal")),
                               ("stage", ("tour", "club", "arena", "festival")), ("hud", (True, False))):
            for value in values:
                with self.subTest(option=option, value=value):
                    self.assertEqual(self.fretboard.schema({option: value}), {option: value})
        self.assertEqual(self.fretboard.schema({"orientation": "Horizontal"}), {"orientation": "horizontal"})

    def test_options_refused(self):
        for options in ({"orientation": "diagonal"}, {"stage": "garage"}, {"hud": "score"}, {"neck": "long"}):
            with self.subTest(options=options):
                with self.assertRaises(cv.Invalid):
                    self.fretboard.schema(options)


if __name__ == "__main__":
    unittest.main()
