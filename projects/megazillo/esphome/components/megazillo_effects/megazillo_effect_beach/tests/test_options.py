"""Unit tests of the options of Megazillo's beach (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Beach(unittest.TestCase):
    def setUp(self):
        self.beach = registry.get(registry.KIND_EFFECT, "beach")

    def test_options(self):
        self.assertEqual(self.beach.schema({}), {})
        self.assertEqual(self.beach.schema({"speed": 2}), {"speed": 2})
        for scene in ("cove", "sky", "waterline"):
            with self.subTest(scene=scene):
                self.assertEqual(self.beach.schema({"scene": scene}), {"scene": scene})
        for wrong in ({"count": 1}, {"scene": "lake"}):
            with self.subTest(wrong=wrong), self.assertRaises(cv.Invalid):
                self.beach.schema(wrong)


if __name__ == "__main__":
    unittest.main()
