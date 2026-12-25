"""Unit tests of the options of Megazillo's crossing (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Crossing(unittest.TestCase):
    def setUp(self):
        self.crossing = registry.get(registry.KIND_EFFECT, "crossing")

    def test_animals(self):
        """A number or its text, as YAML gives both; the C++ reads the text."""
        for value, read in ((6, "6"), ("6", "6"), (1, "1"), (10, "10"), ("random", "random"), ("Random", "random")):
            with self.subTest(value=value):
                self.assertEqual(self.crossing.schema({"animals": value}), {"animals": read})

    def test_animals_out_of_range(self):
        for value in (0, 11, "0", "11", -1, 2.5, "many", True, None):
            with self.subTest(value=value):
                message = f"^animals: {value} is not random nor a whole number from 1 to 10"
                with self.assertRaisesRegex(cv.Invalid, message):
                    self.crossing.schema({"animals": value})


if __name__ == "__main__":
    unittest.main()
