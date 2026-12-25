"""Unit tests of the options of Megazillo's war room (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[4] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class WarRoom(unittest.TestCase):
    def setUp(self):
        self.war_room = registry.get(registry.KIND_EFFECT, "war_room")

    def test_options(self):
        self.assertEqual(self.war_room.schema({}), {})
        self.assertEqual(self.war_room.schema({"speed": 2}), {"speed": 2})
        for style in ("phosphor", "cinema", "archive"):
            with self.subTest(style=style):
                self.assertEqual(self.war_room.schema({"style": style}), {"style": style})
        for wrong in ({"level": 1}, {"style": "tour"}):
            with self.subTest(wrong=wrong), self.assertRaises(cv.Invalid):
                self.war_room.schema(wrong)


if __name__ == "__main__":
    unittest.main()
