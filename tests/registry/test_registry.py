"""Unit tests of the core's type registry (components/zilloscope/registry.py), with ESPHome's Python (the registry
validates with esphome.config_validation): sizes, registrations, type choices and their options as text, mode
options, the configuration of a display and its fingerprint. tools/run_tests.py runs them:

    ~/esphome/venv/bin/python -m unittest discover -s tests/registry
"""
import sys
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "components" / "zilloscope"))

import esphome.config_validation as cv  # noqa: E402

import registry  # noqa: E402

PREFIX = "unittest_"


def name(text):
    return PREFIX + text


class Registered(unittest.TestCase):
    """Registers its types under names of its own, removed afterwards; discover() is not run (no YAML here)."""

    def setUp(self):
        patcher = mock.patch.object(registry, "discover", lambda: None)
        patcher.start()
        self.addCleanup(patcher.stop)
        self.addCleanup(self.forget)

    @staticmethod
    def forget():
        for key in [key for key in registry._TYPES if key[1].startswith(PREFIX)]:
            del registry._TYPES[key]
        for key in [key for key in registry._MODE_PLATFORMS if key.startswith(PREFIX)]:
            del registry._MODE_PLATFORMS[key]


class Sizes(unittest.TestCase):
    def test_bounds_included(self):
        sizes = registry.between(10, 5, 40, 30)
        self.assertTrue(sizes.accepts(10, 5) and sizes.accepts(40, 30))
        self.assertFalse(sizes.accepts(9, 5) or sizes.accepts(40, 31))
        self.assertEqual(str(sizes), "10 x 5 to 40 x 30")

    def test_exactly(self):
        sizes = registry.exactly(35, 25)
        self.assertTrue(sizes.accepts(35, 25))
        self.assertFalse(sizes.accepts(35, 26))
        self.assertEqual(str(sizes), "35 x 25")
        self.assertTrue(registry.ANY_SIZE.accepts(1, 65535))


class Registration(Registered):
    def test_same_type_twice(self):
        registry.register_effect(name("glow"), "a::register")
        registry.register_effect(name("glow"), "a::register")  # the same component imported again: fine
        with self.assertRaisesRegex(ValueError, "registered twice"):
            registry.register_effect(name("glow"), "b::register")

    def test_kinds_apart(self):
        registry.register_effect(name("x"), "a::effects")
        registry.register_screen(name("x"), "a::screens")
        registry.register_view("clock", name("x"), "a::views")
        self.assertEqual(registry.get(registry.KIND_EFFECT, name("x")).register, "a::effects")
        self.assertEqual(registry.get(registry.KIND_SCREEN, name("x")).register, "a::screens")
        self.assertEqual(registry.get("view.clock", name("x")).register, "a::views")
        self.assertIn(name("x"), registry.names(registry.KIND_EFFECT))

    def test_component_is_the_caller(self):
        registry.register_effect(name("mine"), "a::register")
        self.assertEqual(registry.get(registry.KIND_EFFECT, name("mine")).component, __name__)


class TypeChoice(Registered):
    def setUp(self):
        super().setUp()
        schema = cv.Schema({
            cv.Optional("speed", default=2): cv.int_,
            cv.Optional("ratio", default=1.0): cv.float_,
            cv.Optional("loop", default=True): cv.boolean,
            cv.Optional("label"): cv.string,
            cv.Optional("colors"): cv.ensure_list(cv.string),
        })
        registry.register_effect(name("wave"), "a::register", schema=schema, sizes=registry.exactly(35, 25))
        registry.register_screen(name("boot"), "a::screens", slots=("splash",))
        self.effect = registry.type_ref(registry.KIND_EFFECT)

    def test_a_name(self):
        self.assertEqual(self.effect(name("wave")), {
            "kind": "effect", "type": name("wave"), "options": {"speed": "2", "ratio": "1", "loop": "true"}})

    def test_options_as_text(self):
        chosen = self.effect({"type": name("wave"), "speed": 5, "ratio": 0.25, "loop": False, "label": "été"})
        self.assertEqual(chosen["options"], {"speed": "5", "ratio": "0.25", "loop": "false", "label": "été"})

    def test_refusals(self):
        with self.assertRaisesRegex(cv.Invalid, "unknown effect type"):
            self.effect(name("nowhere"))
        with self.assertRaisesRegex(cv.Invalid, "mapping with 'type:'"):
            self.effect({"speed": 1})
        with self.assertRaisesRegex(cv.Invalid, "single value"):
            self.effect({"type": name("wave"), "colors": ["red", "blue"]})
        with self.assertRaises(cv.Invalid):
            self.effect({"type": name("wave"), "speed": "fast"})

    def test_slots(self):
        self.assertEqual(registry.type_ref(registry.KIND_SCREEN, slot="splash")(name("boot"))["type"], name("boot"))
        with self.assertRaisesRegex(cv.Invalid, "cannot fill the slot 'ota'"):
            registry.type_ref(registry.KIND_SCREEN, slot="ota")(name("boot"))

    def test_size(self):
        chosen = self.effect(name("wave"))
        registry.check_size(chosen, 35, 25, "effects")
        with self.assertRaisesRegex(cv.Invalid, "drawn for 35 x 25, not for 192 x 64"):
            registry.check_size(chosen, 192, 64, "effects")

    def test_params_expression(self):
        expression = str(registry.params_expression({"b": "say \"hi\"", "a": "1"}))
        # sorted by key; ESPHome escapes a quote in octal
        self.assertEqual(expression, 'zilloscope::Params{{"a", "1"}, {"b", "say \\042hi\\042"}}')


class ModeOptions(Registered):
    def test_platform_then_view(self):
        registry.register_mode_platform(name("clock"), "clock", "a::modes", lambda config: {"format": config["format"]})
        config = {"format": "24h", "view": {"type": "big_clock", "options": {"color": "255"}}}
        self.assertEqual(registry.mode_params(name("clock"), config),
                         {"format": "24h", "color": "255", "view": "big_clock"})

    def test_without_view_or_params(self):
        registry.register_mode_platform(name("paint"), "paint", "a::modes")
        self.assertEqual(registry.mode_params(name("paint"), {}), {})

    def test_clash(self):
        registry.register_mode_platform(name("clock"), "clock", "a::modes", lambda config: {"color": "1"})
        config = {"view": {"type": "big_clock", "options": {"color": "2"}}}
        with self.assertRaisesRegex(cv.Invalid, "both have the option\\(s\\) color"):
            registry.mode_params(name("clock"), config)


class DisplayConfiguration(Registered):
    def setUp(self):
        super().setUp()
        registry.register_screen(name("screen"), "p::screens")
        registry.register_view("clock", name("face"), "p::views")
        registry.register_effect(name("fire"), "p::effects")
        registry.register_mode_platform(name("clock"), "clock", "zilloscope::clock_register")
        digest = mock.patch.object(registry, "code_digest", lambda: "code-1")
        digest.start()
        self.addCleanup(digest.stop)

    def full(self, **block):
        screen = {"kind": "screen", "type": name("screen"), "options": {}}
        settings = {"project": "lab", "width": 35, "height": 25, "splash": True, "waiting_min_ms": 3000, "seed": 7,
                    "max_brightness": 0.5, "full_white_watts": 12.5, "e131_universe": 1,
                    "screens": {"splash": screen, "ota": screen}}
        settings.update(block)
        return {
            "zilloscope": settings,
            "zilloscope_mode": [{"platform": name("clock"), "name": "time",
                                 "view": {"kind": "view.clock", "type": name("face"), "options": {"size": "2"}}}],
            "zilloscope_effects": [{"name": "fire", "effect": {"kind": "effect", "type": name("fire"),
                                                                "options": {"speed": "3"}}}],
        }

    def test_calls_and_registers(self):
        result = registry.configuration(self.full())
        self.assertEqual(result.registers, ["zilloscope::zilloscope_register", "p::screens",
                                            "zilloscope::clock_register", "p::views", "p::effects"])
        self.assertEqual(result.calls, [
            ("set_screen", "splash", name("screen"), {}),
            ("set_screen", "ota", name("screen"), {}),
            ("add_mode", "time", "clock", {"size": "2", "view": name("face")}),
            ("add_effect", "fire", name("fire"), {"speed": "3"}),
        ])

    def test_settings(self):
        settings = registry.configuration(self.full()).settings
        self.assertEqual(settings["max_brightness"], 128)  # 0.5 of 255, rounded
        self.assertEqual(settings["default_mode"], "")
        self.assertEqual(registry.configuration(self.full(max_brightness=0.0)).settings["max_brightness"], 1)

    def test_fingerprint(self):
        first = registry.configuration(self.full())
        self.assertRegex(first.fingerprint, r"^[0-9a-f]{8}$")
        self.assertEqual(first.code, "code-1")
        self.assertEqual(registry.configuration(self.full()).fingerprint, first.fingerprint)
        self.assertNotEqual(registry.configuration(self.full(seed=8)).fingerprint, first.fingerprint)
        with mock.patch.object(registry, "code_digest", lambda: "code-2"):
            self.assertNotEqual(registry.configuration(self.full()).fingerprint, first.fingerprint)

    def test_fnv1a(self):
        self.assertEqual(registry.fnv1a(""), 0x811C9DC5)
        self.assertEqual(registry.fnv1a("a"), 0xE40C292C)
        self.assertEqual(registry.fnv1a("é"), registry.fnv1a("é"))  # UTF-8 bytes


if __name__ == "__main__":
    unittest.main()


class Discovery(unittest.TestCase):
    """A component that fails to load is named with the type that stays unknown (its error, not only the type)."""

    def test_a_component_that_does_not_load(self):
        import types
        folder = Path(__import__("tempfile").mkdtemp())
        (folder / "unittest_broken").mkdir()
        (folder / "unittest_broken" / "__init__.py").write_text("", encoding="utf-8")
        self.addCleanup(lambda: __import__("shutil").rmtree(folder))
        self.addCleanup(registry._FAILED.clear)

        def get_component(name, exception=False):
            raise SyntaxError("invalid syntax (__init__.py, line 3)")

        with mock.patch("esphome.components.external_components.get_sources",
                        lambda: [types.SimpleNamespace(components_dir=str(folder))]), \
                mock.patch("esphome.loader.get_component", get_component):
            with self.assertRaises(cv.Invalid) as raised:
                registry.type_ref(registry.KIND_EFFECT)(name("nowhere"))
        message = str(raised.exception)
        self.assertIn(f"unknown effect type '{name('nowhere')}'", message)
        self.assertIn("the component unittest_broken failed to load: SyntaxError: invalid syntax", message)
