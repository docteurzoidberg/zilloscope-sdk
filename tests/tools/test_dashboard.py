"""Unit tests of the dashboards (tools/zstool/dashboard.py and the projects' dashboard.py), in each language:

    python3 -m unittest discover -s tests/tools
"""
import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

from zstool import dashboard  # noqa: E402

PROJECTS = sorted(path.parent for path in ROOT.glob("projects/*/home-assistant/dashboard.py"))


def load(script: Path):
    spec = importlib.util.spec_from_file_location(f"dashboard_{script.parent.parent.name}", script)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def names(node):
    """The labels a dashboard shows: titles, headings and names."""
    if isinstance(node, dict):
        for key, value in node.items():
            if key in ("title", "heading", "name") and isinstance(value, str):
                yield value
            else:
                yield from names(value)
    elif isinstance(node, list):
        for value in node:
            yield from names(value)


def paths(config):
    return [view["path"] for view in config["views"]]


class Labels(unittest.TestCase):
    def test_same_keys_in_every_language(self):
        keys = set(dashboard.LABELS["en"])
        for lang in dashboard.LANGUAGES:
            self.assertEqual(set(dashboard.LABELS[lang]), keys, lang)

    def test_language(self):
        root = Path(tempfile.mkdtemp())
        (root / ".env.example").write_text("ZS_LANG=\n", encoding="utf-8")
        self.assertEqual(dashboard.language(None, root=root), "en")
        self.assertEqual(dashboard.language("FR", root=root), "fr")
        (root / ".env").write_text("ZS_LANG=fr\n", encoding="utf-8")
        self.assertEqual(dashboard.language(None, root=root), "fr")
        self.assertEqual(dashboard.language("en", root=root), "en")
        with self.assertRaises(SystemExit):
            dashboard.language("de", root=root)

    def test_parse(self):
        self.assertEqual(dashboard.parse([]), (False, None))
        self.assertEqual(dashboard.parse(["--json", "--lang", "fr"]), (True, "fr"))
        for wrong in (["--lang"], ["--yaml"], ["fr"]):
            with self.assertRaises(SystemExit):
                dashboard.parse(wrong)


@unittest.skipUnless(importlib.util.find_spec("yaml"), "PyYAML (tools/requirements.txt)")
class Projects(unittest.TestCase):
    def config(self, project: Path, lang: str) -> dict:
        module = load(project / "dashboard.py")
        name = project.parent.name.capitalize()
        return dashboard.dashboard(name, module.VIEWS, module.MODES, module.EFFECT_ICONS, module.DEVICE_YAML, lang)

    def test_every_project_in_every_language(self):
        self.assertTrue(PROJECTS)
        french = set(dashboard.LABELS["fr"].values()) - set(dashboard.LABELS["en"].values())
        for project in PROJECTS:
            configs = {lang: self.config(project, lang) for lang in dashboard.LANGUAGES}
            # The views' paths are URLs: the same in every language, in English.
            self.assertEqual(paths(configs["en"]), paths(configs["fr"]), project)
            self.assertNotIn("simulateur", json.dumps(paths(configs["en"])))
            # No French label left in the English dashboard.
            leftovers = [label for label in names(configs["en"]) if label in french or "(simulateur)" in label]
            self.assertEqual(leftovers, [], project)
            # A view that names the display's web page has a row opening it.
            for view, spec in zip(configs["en"]["views"], load(project / "dashboard.py").VIEWS):
                urls = [row["url"] for section in view["sections"] for card in section["cards"]
                        for row in card.get("entities", []) if row.get("type") == "weblink"]
                self.assertEqual(urls, [spec["web"]] if spec.get("web") else [], project)
            # Every mode button has a label in LABELS.
            for _, label, _ in load(project / "dashboard.py").MODES:
                self.assertIn(label, dashboard.LABELS["en"])


if __name__ == "__main__":
    unittest.main()
