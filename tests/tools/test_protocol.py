"""Unit tests of the web channel's one source of numbers (components/zilloscope_web/protocol.json and
tools/gen_protocol.py): the files the device, the page and the relay read are what it gives.

    python3 -m unittest discover -s tests/tools
"""
import json
import sys
import unittest
from pathlib import Path

from helpers import temporary_folder

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

import gen_protocol  # noqa: E402


class Generated(unittest.TestCase):
    def test_files_up_to_date(self):
        stale = gen_protocol.stale(gen_protocol.load())
        self.assertEqual(stale, [], "run tools/gen_protocol.py: these files are not what protocol.json gives")

    def test_ranges(self):
        self.assertEqual(gen_protocol.ranges(gen_protocol.load()),
                         {"paint": (16, 20), "home": (24, 29), "storage": (32, 39), "live": (40, 42),
                          "setup": (48, 55)})


class Refused(unittest.TestCase):
    def source(self, change):
        protocol = json.loads(gen_protocol.SOURCE.read_text(encoding="utf-8"))
        change(protocol)
        path = Path(temporary_folder()) / "protocol.json"
        path.write_text(json.dumps(protocol), encoding="utf-8")
        return path

    def test_overlapping_ranges(self):
        path = self.source(lambda p: p["features"]["home"].update(EXTRA=21))  # home 21..29 crosses nothing...
        gen_protocol.load(path)
        path = self.source(lambda p: p["features"]["home"].update(EXTRA=18))  # ...but 18..29 crosses paint
        with self.assertRaises(SystemExit):
            gen_protocol.load(path)

    def test_taken_or_built_in_number(self):
        with self.assertRaises(SystemExit):
            gen_protocol.load(self.source(lambda p: p["features"]["storage"].update(EXTRA=33)))
        with self.assertRaises(SystemExit):
            gen_protocol.load(self.source(lambda p: p["features"]["storage"].update(EXTRA=5)))


if __name__ == "__main__":
    unittest.main()
