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
        for option in ("bars", "combos"):
            for value in (True, False):
                with self.subTest(option=option, value=value):
                    self.assertEqual(self.fighters.schema({option: value}), {option: value})

    def test_options_refused(self):
        for options in ({"bars": "sometimes"}, {"rounds": 3}):
            with self.subTest(options=options), self.assertRaises(cv.Invalid):
                self.fighters.schema(options)


if __name__ == "__main__":
    unittest.main()
