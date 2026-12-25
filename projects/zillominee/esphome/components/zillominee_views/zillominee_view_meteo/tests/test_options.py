"""Unit tests of the options of the Zillominee's weather view (../__init__.py), run by tools/run_tests.py with ESPHome's
Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Weather(unittest.TestCase):
    def setUp(self):
        self.schema = registry.get(registry.view_kind("weather"), "zillominee_meteo").schema

    def test_temperature_colours(self):
        """The steps in one text, as the C++ reads them."""
        steps = [{"below": 0, "color": "#A271FF"}, {"below": 12.5, "color": "#61d3e3"}, {"color": "#ff3c28"}]
        self.assertEqual(self.schema({"temp_colors": steps})["temp_colors"], "0:#a271ff;12.5:#61d3e3;:#ff3c28")
        for wrong in ([{"below": 0, "color": 0xA271FF}, {"color": "#ff3c28"}],  # a colour that is not a text
                      [{"color": "#ff3c28"}]):  # one step
            with self.subTest(steps=wrong), self.assertRaises(cv.Invalid):
                self.schema({"temp_colors": wrong})


if __name__ == "__main__":
    unittest.main()
