"""Unit tests of the options of Megazillo's llamas (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[4] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Llamas(unittest.TestCase):
    def setUp(self):
        self.llamas = registry.get(registry.KIND_EFFECT, "llamas")

    def test_options(self):
        self.assertEqual(self.llamas.schema({}), {})
        self.assertEqual(self.llamas.schema({"speed": 2}), {"speed": 2})
        for style in ("pixel", "wool", "weaving"):
            with self.subTest(style=style):
                self.assertEqual(self.llamas.schema({"style": style}), {"style": style})
        for wrong in ({"count": 1}, {"style": "tour"}):
            with self.subTest(wrong=wrong), self.assertRaises(cv.Invalid):
                self.llamas.schema(wrong)


if __name__ == "__main__":
    unittest.main()
