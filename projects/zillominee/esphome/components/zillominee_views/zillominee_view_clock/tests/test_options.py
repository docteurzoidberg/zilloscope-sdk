"""Unit tests of the options of the Zillominee's clock view (../__init__.py), run by tools/run_tests.py with ESPHome's
Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Clock(unittest.TestCase):
    def setUp(self):
        self.schema = registry.get(registry.view_kind("clock"), "zillominee_clock").schema

    def test_colours(self):
        """A colour is written "#rrggbb", and only so; the C++ reads it in lower case."""
        self.assertEqual(self.schema({"hour_color": "#A271FF"})["hour_color"], "#a271ff")
        for value in (0xA271FF, "a271ff", "0xa271ff"):
            with self.subTest(value=value), self.assertRaises(cv.Invalid):
                self.schema({"hour_color": value})


if __name__ == "__main__":
    unittest.main()
