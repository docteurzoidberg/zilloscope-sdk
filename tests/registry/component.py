"""A component's __init__.py loaded for the unit tests of its options, with the core's registry in the place of
esphome.components.zilloscope's, as ESPHome gives it. For the tests here and those of the components of their own
(<component>/tests/test_*.py)."""
import importlib.util
import sys
import types
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "components" / "zilloscope"))

import registry  # noqa: E402


def load(component: Path):
    """The module of the component's folder; esphome.components.zilloscope stands in only while it loads."""
    package = types.ModuleType("esphome.components.zilloscope")
    package.registry = registry
    spec = importlib.util.spec_from_file_location(f"unittest_{component.name}", component / "__init__.py")
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"esphome.components.zilloscope": package}):
        spec.loader.exec_module(module)
    return module
