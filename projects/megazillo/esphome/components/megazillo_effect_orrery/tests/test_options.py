"""Unit tests of the options of Megazillo's orrery (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[4] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Orrery(unittest.TestCase):
    PLANETS = ("mercury", "venus", "earth", "mars", "jupiter", "saturn", "uranus", "neptune", "pluto")

    def setUp(self):
        self.orrery = registry.get(registry.KIND_EFFECT, "orrery")

    def test_bodies(self):
        """Each style has the planets, and a body of its own; the journey is the default."""
        for style, own in (({}, "sun"), ({"style": "journey"}, "sun"), ({"style": "orbit"}, "moon")):
            for planet in ("tour", own, *self.PLANETS):
                with self.subTest(style=style, planet=planet):
                    options = {**style, "planet": planet}
                    self.assertEqual(self.orrery.schema(options), options)
            self.assertEqual(self.orrery.schema(style), style)

    def test_bodies_of_the_other_style(self):
        for style, other, own in (({}, "moon", "journey style has no moon; its bodies: sun, mercury, .*, pluto"),
                                  ({"style": "orbit"}, "sun", "orbit style has no sun; its bodies: mercury, .*, moon")):
            with self.subTest(style=style):
                with self.assertRaisesRegex(cv.Invalid, f"^orrery: the {own}, or tour"):
                    self.orrery.schema({**style, "planet": other})
        with self.assertRaises(cv.Invalid):
            self.orrery.schema({"planet": "vulcan"})


if __name__ == "__main__":
    unittest.main()
