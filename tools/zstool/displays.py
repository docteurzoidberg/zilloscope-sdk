"""The displays the tools know: every projects/<name>/esphome/devices/<name>.yaml (the shared YAML, without the
hardware; the hardware files are <name>-<chip>.yaml), and the core's test project, testbed."""
from pathlib import Path

from . import ROOT

TESTBED = "testbed"


def displays(root: Path = ROOT) -> dict:
    """The shared YAML of each display, by name: the projects in alphabetical order, then testbed."""
    found = {}
    for project in sorted(path for path in (root / "projects").iterdir() if path.is_dir()):
        yaml = project / "esphome" / "devices" / f"{project.name}.yaml"
        if yaml.is_file():
            found[project.name] = yaml
    testbed = root / "tests" / "esphome" / "devices" / f"{TESTBED}.yaml"
    if testbed.is_file():
        found[TESTBED] = testbed
    return found
