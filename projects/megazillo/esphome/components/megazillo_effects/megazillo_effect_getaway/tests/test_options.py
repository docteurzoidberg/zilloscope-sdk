"""Unit tests of the options of Megazillo's getaway (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[5] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class Getaway(unittest.TestCase):
    def setUp(self):
        self.getaway = registry.get(registry.KIND_EFFECT, "getaway")

    def test_zoom_level(self):
        """A number or its text, or dynamic; the C++ reads the text."""
        for value, read in ((1, "1"), (1.0, "1"), ("1", "1"), (0.5, "0.5"), (1.5, "1.5"), ("0.75", "0.75"),
                            ("dynamic", "dynamic"), ("Dynamic", "dynamic")):
            with self.subTest(value=value):
                self.assertEqual(self.getaway.schema({"zoom_level": value}), {"zoom_level": read})

    def test_zoom_level_refused(self):
        for value in (0, 0.4, 1.6, "2", -1, "high", "nan", "inf", True, None):
            with self.subTest(value=value):
                message = f"^zoom_level: {value} is not dynamic nor a number from 0.5 to 1.5"
                with self.assertRaisesRegex(cv.Invalid, message):
                    self.getaway.schema({"zoom_level": value})

    def test_zoom_level_on_the_test_bench(self):
        """What it offers is what the schema takes."""
        schema = self.getaway.schema.schema
        validator = next(schema[key] for key in schema if key == "zoom_level")
        self.assertEqual(validator.zs_option["choices"][:3], ["dynamic", "0.5", "0.6"])
        for choice in validator.zs_option["choices"]:
            with self.subTest(choice=choice):
                self.assertEqual(self.getaway.schema({"zoom_level": choice}), {"zoom_level": choice})


if __name__ == "__main__":
    unittest.main()
