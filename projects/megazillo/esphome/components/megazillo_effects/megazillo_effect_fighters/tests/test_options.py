"""Unit tests of the options of Megazillo's fighters (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Fighters(unittest.TestCase):
    def setUp(self):
        self.fighters = registry.get(registry.KIND_EFFECT, "fighters")

    def test_options(self):
        """Every value of an option; none is needed: the C++ has the defaults."""
        self.assertEqual(self.fighters.schema({}), {})
        fighters = ("any", "squall", "kiln", "brine", "thistle", "volta", "moth")
        for option, values in (("bars", (True, False)), ("combos", (True, False)), ("left", fighters), ("right", fighters),
                               ("place", ("in_turn", "harbour", "glassworks", "market", "greenhouse", "observatory",
                                          "aquarium"))):
            for value in values:
                with self.subTest(option=option, value=value):
                    self.assertEqual(self.fighters.schema({option: value}), {option: value})

    def test_its_pack_of_assets(self):
        file, = registry.load_assets([self.fighters])
        sections = registry.assets_module().read(file.data).sections
        self.assertEqual(len(sections), 6 * 4 + 6 * 3)  # fighters_pictures.h
        for place in ("harbour", "glassworks", "market", "greenhouse", "observatory", "aquarium"):
            self.assertIn(f"{place}_cells", sections)

    def test_options_refused(self):
        for options in ({"bars": "sometimes"}, {"rounds": 3}, {"place": "moon"}, {"left": "nobody"},
                        {"left": "moth", "right": "moth"}):
            with self.subTest(options=options), self.assertRaises(cv.Invalid):
                self.fighters.schema(options)

    def test_two_fighters(self):
        """Anybody may be asked for on a side, or on both when they differ."""
        for options in ({"left": "moth", "right": "kiln"}, {"left": "any", "right": "any"}, {"right": "volta"}):
            with self.subTest(options=options):
                self.assertEqual(self.fighters.schema(options), options)


if __name__ == "__main__":
    unittest.main()
