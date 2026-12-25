"""Unit tests of the options of Megazillo's vu_meter (../__init__.py), run by tools/run_tests.py with ESPHome's Python."""
import re
import sys
import unittest
from pathlib import Path

COMPONENT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(COMPONENT.parents[4] / "tests" / "registry"))

import esphome.config_validation as cv  # noqa: E402

from component import load, registry  # noqa: E402

load(COMPONENT)


class VuMeter(unittest.TestCase):
    def setUp(self):
        self.vu_meter = registry.get(registry.KIND_EFFECT, "vu_meter")

    def test_finish(self):
        for finish in ("random", "cream", "blue", "green", "night"):
            with self.subTest(finish=finish):
                self.assertEqual(self.vu_meter.schema({"finish": finish}), {"finish": finish})
                options = {"style": "dials", "finish": finish}
                self.assertEqual(self.vu_meter.schema(options), options)
        with self.assertRaises(cv.Invalid):
            self.vu_meter.schema({"finish": "pink"})

    def test_finish_is_that_of_the_dials(self):
        self.assertEqual(self.vu_meter.schema({"style": "cassette", "speed": 2}), {"style": "cassette", "speed": 2})
        for finish in ("random", "cream"):
            with self.subTest(finish=finish):
                with self.assertRaisesRegex(cv.Invalid, "^vu_meter: finish is that of the dials.*remove finish"):
                    self.vu_meter.schema({"style": "cassette", "finish": finish})

    def test_needs_the_microphone(self):
        self.assertEqual(self.vu_meter.extensions, {"mic": registry.REQUIRED})

    def test_names_of_the_finishes(self):
        """The options are the names in the C++ (vu_meter_art.h), which takes another name for random."""
        art = (COMPONENT / "vu_meter_art.h").read_text(encoding="utf-8")
        names = re.findall(r'^    \{"(\w+)",$', art, re.MULTILINE)
        self.assertEqual(names, ["cream", "blue", "green", "night"])
        for name in names:
            self.vu_meter.schema({"finish": name})


if __name__ == "__main__":
    unittest.main()
