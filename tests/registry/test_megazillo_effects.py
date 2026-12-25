"""Unit tests of the options of Megazillo's effects (projects/megazillo/esphome/components/megazillo_effects/
__init__.py) that a plain list of values does not check: those that cannot go together. The module is loaded with the
core's registry in the place of esphome.components.zilloscope's, as ESPHome gives it; run by tools/run_tests.py:

    ~/esphome/venv/bin/python -m unittest discover -s tests/registry
"""
import re
import unittest

import esphome.config_validation as cv

from component import ROOT, load, registry

EFFECTS = ROOT / "projects" / "megazillo" / "esphome" / "components" / "megazillo_effects"
load(EFFECTS)


if __name__ == "__main__":
    unittest.main()
