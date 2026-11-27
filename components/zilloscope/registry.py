"""Python side of the type registry (registry.h): every screen, notification screen, mode view and effect type a
device can choose in its YAML.

A component that brings types registers them when ESPHome imports it (all components are loaded before any schema
is checked), with:
- the C++ function that adds them to the registry at run time (e.g. "zillominee::zillominee_screens_register"),
  called once by the generated code before the device's configuration;
- the display sizes the type accepts, checked against the zilloscope: width and height (final validation);
- the schema of its options, turned into text for the C++ factory (params.h).

In the YAML a type is chosen by name, or by a mapping with `type:` and its options:

    boot: zillominee_boot
    boot: { type: zillominee_boot, speed: 2 }
"""
from dataclasses import dataclass, field

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.core import CORE
from esphome.cpp_generator import RawExpression
from esphome.helpers import cpp_string_escape

KIND_SCREEN = "screen"
KIND_NOTIFICATION = "notification"
KIND_EFFECT = "effect"


def view_kind(mode_type):
    """Kind of the views of a mode type ("view.clock")."""
    return f"view.{mode_type}"


@dataclass(frozen=True)
class Sizes:
    """Display sizes a type accepts, bounds included."""

    min_width: int = 1
    min_height: int = 1
    max_width: int = 65535
    max_height: int = 65535

    def accepts(self, width, height):
        return self.min_width <= width <= self.max_width and self.min_height <= height <= self.max_height

    def __str__(self):
        if (self.min_width, self.min_height) == (self.max_width, self.max_height):
            return f"{self.min_width} x {self.min_height}"
        return f"{self.min_width} x {self.min_height} to {self.max_width} x {self.max_height}"


ANY_SIZE = Sizes()


def exactly(width, height):
    return Sizes(width, height, width, height)


def between(min_width, min_height, max_width, max_height):
    return Sizes(min_width, min_height, max_width, max_height)


@dataclass
class TypeInfo:
    kind: str
    name: str
    register: str  # C++ function taking a zilloscope::Registry &
    sizes: Sizes = ANY_SIZE
    schema: cv.Schema = field(default_factory=lambda: cv.Schema({}))
    slots: tuple = ()  # screens: the slots it can fill (empty: any)


_TYPES = {}
_MODE_PLATFORMS = {}


@dataclass
class ModePlatform:
    """A mode platform (zilloscope_mode:): the C++ type it adds, its registration function, and its options from its
    validated configuration (the view's are added by zilloscope_mode)."""

    mode_type: str
    register: str
    params: object = None  # function(config) -> {key: text}, or None


def register_mode_platform(platform, mode_type, register, params=None):
    _MODE_PLATFORMS[platform] = ModePlatform(mode_type, register, params)


def mode_platform(platform):
    return _MODE_PLATFORMS.get(platform)


def mode_params(platform, config):
    """Options of a mode: its platform's, then its view's (with `view` = the view's type)."""
    info = _MODE_PLATFORMS[platform]
    params = dict(info.params(config) if info.params else {})
    view = config.get("view")
    if view is not None:
        params.update(view["options"])
        params["view"] = view["type"]
    return params


def _add(info):
    key = (info.kind, info.name)
    if key in _TYPES and _TYPES[key].register != info.register:
        raise ValueError(f"zilloscope: {info.kind} type '{info.name}' registered twice")
    _TYPES[key] = info


def register_screen(name, register, *, sizes=ANY_SIZE, schema=None, slots=()):
    _add(TypeInfo(KIND_SCREEN, name, register, sizes, schema or cv.Schema({}), tuple(slots)))


def register_notification(name, register, *, sizes=ANY_SIZE, schema=None):
    _add(TypeInfo(KIND_NOTIFICATION, name, register, sizes, schema or cv.Schema({})))


def register_view(mode_type, name, register, *, sizes=ANY_SIZE, schema=None):
    _add(TypeInfo(view_kind(mode_type), name, register, sizes, schema or cv.Schema({})))


def register_effect(name, register, *, sizes=ANY_SIZE, schema=None):
    _add(TypeInfo(KIND_EFFECT, name, register, sizes, schema or cv.Schema({})))


def get(kind, name):
    return _TYPES.get((kind, name))


def names(kind):
    return sorted(name for k, name in _TYPES if k == kind)


def _option_text(value):
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, float) and value.is_integer():
        return str(int(value))
    return str(value)


def type_ref(kind, *, slot=None):
    """Validator of a type choice: a name, or a mapping with `type:` and options. Result: {kind, type, options},
    options as text."""

    def validate(value):
        if isinstance(value, str):
            value = {"type": value}
        if not isinstance(value, dict) or "type" not in value:
            raise cv.Invalid(f"expected a {kind} type name, or a mapping with 'type:' and its options")
        name = cv.string_strict(value["type"])
        info = get(kind, name)
        if info is None:
            known = ", ".join(names(kind)) or "none: load the component that brings them"
            raise cv.Invalid(f"unknown {kind} type '{name}' (known: {known})")
        if slot is not None and info.slots and slot not in info.slots:
            raise cv.Invalid(f"{kind} type '{name}' cannot fill the slot '{slot}' (only {', '.join(info.slots)})")
        options = info.schema({k: v for k, v in value.items() if k != "type"})
        return {"kind": kind, "type": name, "options": {k: _option_text(v) for k, v in options.items()}}

    return validate


def check_size(ref, width, height, where):
    """Raises cv.Invalid if the type chosen by `ref` (a type_ref result) refuses the display size."""
    info = get(ref["kind"], ref["type"])
    if info is not None and not info.sizes.accepts(width, height):
        raise cv.Invalid(
            f"{where}: {ref['kind']} type '{ref['type']}' is drawn for {info.sizes}, not for {width} x {height}"
        )


def params_expression(params):
    """C++ zilloscope::Params literal of a {key: text} mapping."""
    items = ", ".join(f"{{{cpp_string_escape(k)}, {cpp_string_escape(v)}}}" for k, v in sorted(params.items()))
    return RawExpression(f"zilloscope::Params{{{items}}}")


def emit_register(core, kind, type_name):
    """Generated code: the C++ registration of a type's component, once per device."""
    info = get(kind, type_name)
    emit_register_function(core, info.register)


def emit_register_function(core, function):
    done = CORE.data.setdefault("zilloscope", {}).setdefault("registered", set())
    if function in done:
        return
    done.add(function)
    cg.add(RawExpression(f"{function}({core}->registry())"))
