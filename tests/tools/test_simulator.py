"""Unit tests of tools/simulator.py: the pages that may drive a simulator.

    python3 -m unittest discover -s tests/tools
"""
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

import simulator  # noqa: E402


class Origins(unittest.TestCase):
    def origins(self, values):
        with mock.patch.object(simulator.env, "get", lambda key, default=None: values.get(key, default)):
            return simulator.page_origins()

    def test_home_assistant(self):
        self.assertEqual(self.origins({"ZS_HA_HOST": "ha.lan"}), "http://ha.lan:8123,https://ha.lan:8123")

    def test_more_listed(self):
        self.assertEqual(self.origins({"ZS_HA_HOST": "ha.lan", "ZS_SIM_ORIGINS": " https://ha.example.org, ,"}),
                         "http://ha.lan:8123,https://ha.lan:8123,https://ha.example.org")

    def test_none(self):
        self.assertEqual(self.origins({}), "")


if __name__ == "__main__":
    unittest.main()
