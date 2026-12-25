"""Unit tests of the options of Megazillo's warp (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Warp(unittest.TestCase):
    def setUp(self):
        self.warp = registry.get(registry.KIND_EFFECT, "warp")

    def test_ludicrous(self):
        for value in ("tour", "red", "green", "blue", "gold"):
            with self.subTest(value=value):
                self.assertEqual(self.warp.schema({"ludicrous": value, "hud": False, "speed": 2}),
                                 {"ludicrous": value, "hud": False, "speed": 2})
        with self.assertRaises(cv.Invalid):
            self.warp.schema({"ludicrous": "purple"})

    def test_ludicrous_goes_without_tunnel_nor_colors(self):
        for others, named, them in (({"tunnel": True}, "tunnel", "it"), ({"colors": True}, "colors", "it"),
                                    ({"tunnel": True, "colors": False}, "tunnel", "it"),
                                    ({"tunnel": True, "colors": True}, "tunnel and colors", "them")):
            with self.subTest(others=others):
                message = f"^warp: {named} cannot go with ludicrous.*: remove {them}, or"
                with self.assertRaisesRegex(cv.Invalid, message):
                    self.warp.schema({"ludicrous": "tour", **others})
                self.assertEqual(self.warp.schema(others), others)  # fine in the usual jump

    def test_ludicrous_goes_with_what_is_off(self):
        for others in ({"tunnel": False}, {"colors": False}, {"tunnel": False, "colors": False}):
            with self.subTest(others=others):
                options = {"ludicrous": "tour", **others}
                self.assertEqual(self.warp.schema(options), options)


if __name__ == "__main__":
    unittest.main()
