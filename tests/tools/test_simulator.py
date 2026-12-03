"""Unit tests of tools/simulator.py: the pages that may drive a simulator.

    python3 -m unittest discover -s tests/tools
"""
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

import simulator  # noqa: E402


class Settings(unittest.TestCase):
    """The ports: the project's JSON, under the ZS_*PORT variables the server reads first (TL8)."""

    def test_json(self):
        values = simulator.settings("zillominee", {})
        self.assertEqual((values["port"], values["web_port"]), (8771, 8781))

    def test_environment_first(self):
        values = simulator.settings("zillominee", {"ZS_PORT": "8790", "ZS_API_PORT": "7000", "ZS_E131_PORT": " "})
        # The Zillominee's JSON sets its web_port: ZS_PORT does not move it, as in the server
        self.assertEqual((values["port"], values["api_port"], values["web_port"]), (8790, 7000, 8781))
        self.assertEqual(values["e131_port"], simulator.settings("zillominee", {})["e131_port"])

    def test_not_a_port(self):
        with self.assertRaises(SystemExit):
            simulator.settings("zillominee", {"ZS_WEB_PORT": "abc"})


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
