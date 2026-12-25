"""Unit tests of the ripple effect's declaration (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(Path(__file__).resolve().parents[1])


class Ripple(unittest.TestCase):
    def setUp(self):
        self.ripple = registry.get(registry.KIND_EFFECT, "ripple")

    def test_declared(self):
        self.assertEqual((self.ripple.register, self.ripple.icon, self.ripple.sources),
                         ("zilloscope_test::register_ripple", "mdi:radar", ()))

    def test_speed(self):
        self.assertEqual(self.ripple.schema({"speed": 2}), {"speed": 2})
        with self.assertRaises(cv.Invalid):
            self.ripple.schema({"speed": "fast"})


if __name__ == "__main__":
    unittest.main()
