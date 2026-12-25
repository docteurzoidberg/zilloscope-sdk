"""Unit tests of the options of Megazillo's ducks (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[4] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Ducks(unittest.TestCase):
    def setUp(self):
        self.ducks = registry.get(registry.KIND_EFFECT, "ducks")

    def test_options(self):
        """Every value of an option; none is needed: the C++ has the defaults."""
        self.assertEqual(self.ducks.schema({}), {})
        for option, values in (("style", ("pond", "bath", "dance", "squadron", "popart")), ("ducks", (2, 9)),
                               ("plumage", ("mixed", "yellow", "white", "mallard", "pink", "blue")),
                               ("costume", ("random", "none", "party", "crown", "top_hat", "pirate", "cap", "propeller",
                                            "viking", "santa", "bow", "shades")),
                               ("time", ("cycling", "day", "sunset", "night")), ("quack", ("quack", "coin", "none")),
                               ("gags", (True, False)), ("speed", (0.5, 2))):
            for value in values:
                with self.subTest(option=option, value=value):
                    self.assertEqual(self.ducks.schema({option: value}), {option: value})

    def test_options_refused(self):
        for options in ({"style": "lake"}, {"ducks": 1}, {"ducks": 10}, {"plumage": "green"}, {"costume": "wig"},
                        {"time": "noon"}, {"quack": "woof"}, {"style": "bath", "bubbles": 31}):
            with self.subTest(options=options), self.assertRaises(cv.Invalid):
                self.ducks.schema(options)

    def test_options_of_other_styles(self):
        """An option that a style would not look at is refused there."""
        for option, value, styles in (("plumage", "pink", ("pond", "bath", "dance", "squadron")),
                                      ("time", "night", ("pond", "squadron")), ("bubbles", 20, ("bath",))):
            for style in ("pond", "bath", "dance", "squadron", "popart"):
                options = {"style": style, option: value}
                with self.subTest(options=options):
                    if style in styles:
                        self.assertEqual(self.ducks.schema(options), options)
                    else:
                        with self.assertRaises(cv.Invalid):
                            self.ducks.schema(options)
        with self.assertRaises(cv.Invalid):
            self.ducks.schema({"bubbles": 20})  # the pond, by default


if __name__ == "__main__":
    unittest.main()
