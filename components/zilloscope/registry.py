"""Python side of the type registry (registry.h): every screen, notification screen, mode view and effect type a
device can choose in its YAML.

A component that brings types registers them when it is imported, with:
- the C++ function that adds them to the registry at run time (e.g. "zillominee::zillominee_screens_register"),
  called once by the generated code before the device's configuration;
- the display sizes the type accepts, checked against the zilloscope: width and height (final validation);
- the schema of its options, turned into text for the C++ factory (params.h);
- for an effect, the capabilities it uses (required or optional), checked against those the display enables.

Such a component is not declared in the YAML: a type it does not know yet makes the registry import the local
external components (discover), and the components that use types load the ones that bring them (auto_load). A
type with its own sources is compiled only when used (source_filter).

In the YAML a type is chosen by name, or by a mapping with `type:` and its options:

    waiting: zillominee_waiting
    waiting: { type: zillominee_waiting, speed: 2 }
"""
from dataclasses import dataclass, field
import functools
import json
from pathlib import Path
import sys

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


# ---- capabilities: optional hardware functions a display enables in its YAML (zilloscope: capabilities:), at build
# time. The device binds each one to a generic ESPHome component in its hardware YAML; the simulator brings its own,
# or reports it absent. An effect says which ones it uses: REQUIRED (refused by esphome config without it; at run
# time, absent, it shows its unavailable screen) or OPTIONAL (it runs without it, minus what depends on it). An option
# that needs one is marked with needs().

# Their names, in this order (plans: PLAN-CAPABILITIES). clock: a battery-backed real-time clock; light: an
# illuminance sensor; motion: an IMU (ESPHome's motion component); presence: a presence sensor; sd: a microSD card;
# sound: a speaker; sound_level: a microphone's sound level.
CAPABILITIES = ("clock", "light", "motion", "presence", "sd", "sound", "sound_level")
REQUIRED = "required"
OPTIONAL = "optional"


def _check_capabilities(capabilities, what):
    """A type's capabilities as {name: REQUIRED or OPTIONAL}; ValueError for an unknown name or use (a mistake in the
    component that registers the type, not in a YAML)."""
    checked = {}
    for capability, use in dict(capabilities or {}).items():
        if capability not in CAPABILITIES:
            raise ValueError(f"zilloscope: {what}: unknown capability '{capability}' (known: {', '.join(CAPABILITIES)})")
        if use not in (REQUIRED, OPTIONAL):
            raise ValueError(f"zilloscope: {what}: capability '{capability}' is '{use}', not '{REQUIRED}' or "
                             f"'{OPTIONAL}'")
        checked[capability] = use
    return checked


def capability_mask(names):
    """The CapabilityMask of capabilities.h for these names: bit n for CAPABILITIES[n]."""
    return sum(1 << index for index, capability in enumerate(CAPABILITIES) if capability in names)


def needs(capability, validator):
    """An option's validator, marked as needing a capability: a YAML that sets the option on a display without the
    capability is refused (check_capabilities). The option's value is validated by `validator`."""
    _check_capabilities({capability: REQUIRED}, "needs()")

    def validate(value):
        return validator(value)

    validate.zs_needs = capability
    validate.zs_inner = validator
    return validate


def check_capabilities(ref, enabled, where):
    """Raises cv.Invalid if the type chosen by `ref` (a type_ref result) requires a capability the display does not
    enable, or if one of its options needs one."""
    info = get(ref["kind"], ref["type"])
    if info is None:
        return
    enabled = set(enabled)
    missing = [capability for capability, use in sorted(info.capabilities.items())
               if use == REQUIRED and capability not in enabled]
    if missing:
        raise cv.Invalid(f"{where}: {ref['kind']} type '{ref['type']}' requires the capabilit"
                         f"{'ies' if len(missing) > 1 else 'y'} {', '.join(missing)}: enable "
                         f"{'them' if len(missing) > 1 else 'it'} in zilloscope: capabilities:")
    for option, capability in sorted(ref.get("needs", {}).items()):
        if capability not in enabled:
            raise cv.Invalid(f"{where}: option '{option}' of {ref['kind']} type '{ref['type']}' needs the capability "
                             f"{capability}: enable it in zilloscope: capabilities:, or remove the option")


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
    # Its own source files in its component (by name), and that component's module: the device compiles them only when
    # its YAML uses the type (source_filter); a type without them is always compiled.
    sources: tuple = ()
    component: str = ""
    # Effects: the capabilities it uses, {name: REQUIRED or OPTIONAL}.
    capabilities: dict = field(default_factory=dict)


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
    """Options of a mode: its platform's, then its view's (with `view` = the view's type). cv.Invalid when both have
    an option of the same name (zilloscope's final validation calls it, so that esphome config tells it)."""
    info = _MODE_PLATFORMS[platform]
    params = dict(info.params(config) if info.params else {})
    view = config.get("view")
    if view is not None:
        shared = sorted(set(params) & (set(view["options"]) | {"view"}))
        if shared:
            # The controller gets one set of options: a view's would silently replace the platform's.
            raise cv.Invalid(f"mode platform '{platform}' and its view '{view['type']}' both have the option(s) "
                             f"{', '.join(shared)}")
        params.update(view["options"])
        params["view"] = view["type"]
    return params


def _add(info):
    key = (info.kind, info.name)
    if key in _TYPES and _TYPES[key].register != info.register:
        raise ValueError(f"zilloscope: {info.kind} type '{info.name}' registered twice")
    _TYPES[key] = info


def _caller():
    """Module of the component calling register_*: the one that brings the type."""
    return sys._getframe(2).f_globals.get("__name__", "")


def register_screen(name, register, *, sizes=ANY_SIZE, schema=None, slots=(), sources=(), component=""):
    _add(TypeInfo(KIND_SCREEN, name, register, sizes, schema or cv.Schema({}), tuple(slots), tuple(sources), component or _caller()))


def register_notification(name, register, *, sizes=ANY_SIZE, schema=None, sources=(), component=""):
    _add(TypeInfo(KIND_NOTIFICATION, name, register, sizes, schema or cv.Schema({}), (), tuple(sources), component or _caller()))


def register_view(mode_type, name, register, *, sizes=ANY_SIZE, schema=None, sources=(), component=""):
    _add(TypeInfo(view_kind(mode_type), name, register, sizes, schema or cv.Schema({}), (), tuple(sources), component or _caller()))


def register_effect(name, register, *, sizes=ANY_SIZE, schema=None, sources=(), component="", capabilities=None):
    """capabilities: the ones it uses, {name: REQUIRED or OPTIONAL} (CAPABILITIES)."""
    _add(TypeInfo(KIND_EFFECT, name, register, sizes, schema or cv.Schema({}), (), tuple(sources), component or _caller(),
                  _check_capabilities(capabilities, f"effect type '{name}'")))


def source_filter(component):
    """FILTER_SOURCE_FILES of a component bringing types with their own sources: the files of the types the device's
    YAML does not use (ESPHome compiles the declared components whole; their simulator compiles everything, for the
    test bench). A file shared with a used type stays."""

    def unused_sources():
        used = set(configuration(CORE.config).registers)
        mine = [info for info in _TYPES.values() if info.component == component]
        keep = {source for info in mine if info.register in used for source in info.sources}
        return sorted({source for info in mine if info.register not in used for source in info.sources} - keep)

    return unused_sources


def get(kind, name):
    return _TYPES.get((kind, name))


def names(kind):
    return sorted(name for k, name in _TYPES if k == kind)


def _option_text(value):
    """An option as the C++ reads it (params.h): text. Only scalars: a list or a mapping has no such text."""
    if isinstance(value, (list, tuple, dict)):
        raise cv.Invalid(f"an option is a single value, not {type(value).__name__} {value!r}")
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
            discover()
            info = get(kind, name)
        if info is None:
            known = ", ".join(names(kind)) or "none: load the component that brings them"
            failed = "".join(f"; the component {component} failed to load: {why}"
                             for component, why in sorted(_FAILED.items()))
            raise cv.Invalid(f"unknown {kind} type '{name}' (known: {known}){failed}")
        if slot is not None and info.slots and slot not in info.slots:
            raise cv.Invalid(f"{kind} type '{name}' cannot fill the slot '{slot}' (only {', '.join(info.slots)})")
        given = {k: v for k, v in value.items() if k != "type"}
        options = info.schema(given)
        ref = {"kind": kind, "type": name, "options": {k: _option_text(v) for k, v in options.items()}}
        # The options written in the YAML (not those set by a default) that need a capability (needs()).
        wanted = {str(key): getattr(validator, "zs_needs", None) for key, validator in info.schema.schema.items()
                  if str(key) in given}
        wanted = {option: capability for option, capability in wanted.items() if capability}
        if wanted:
            ref["needs"] = wanted
        return ref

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


# ---- the configuration of a display, as the device and its simulator apply it

def fnv1a(text):
    value = 2166136261
    for byte in text.encode():
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return value


@dataclass
class Configuration:
    """What the device's controller is given by its YAML: settings, registration functions (in call order) and the
    configuration calls (method, name, type, params). The fingerprint identifies it, with the version of the code
    (code_digest): the device publishes it in its display state, the simulator and the mirrors have it compiled in
    (tools/gen_config.py)."""

    project: str
    settings: dict
    registers: list
    calls: list
    fingerprint: str
    code: str = ""  # code_digest, part of the fingerprint


def configuration(full):
    """The Configuration of a validated configuration (the whole device, or the shared YAML in gen_config)."""
    block = full["zilloscope"]
    registers = ["zilloscope::zilloscope_register"]

    def need(function):
        if function not in registers:
            registers.append(function)

    calls = []
    for slot, ref in block["screens"].items():
        need(get(ref["kind"], ref["type"]).register)
        calls.append(("set_screen", slot, ref["type"], dict(ref["options"])))
    for mode in full.get("zilloscope_mode", []):
        info = mode_platform(mode["platform"])
        need(info.register)
        if "view" in mode:
            need(get(mode["view"]["kind"], mode["view"]["type"]).register)
        calls.append(("add_mode", mode["name"], info.mode_type, mode_params(mode["platform"], mode)))
    for effect in full.get("zilloscope_effects", []):
        ref = effect["effect"]
        need(get(ref["kind"], ref["type"]).register)
        calls.append(("add_effect", effect["name"], ref["type"], dict(ref["options"])))

    settings = {
        "width": int(block["width"]),
        "height": int(block["height"]),
        "default_mode": str(block.get("default_mode", "")),
        "splash": bool(block["splash"]),
        "waiting_min_ms": int(block["waiting_min_ms"]),
        "seed": int(block["seed"]),
        "max_brightness": max(1, round(float(block["max_brightness"]) * 255)),
        "full_white_watts": float(block["full_white_watts"]),
        "power_gamma": float(block.get("power_gamma", 1.0)),
        "max_watts": float(block.get("max_watts", 0)),
        "e131_universe": int(block["e131_universe"]),
    }
    # The enabled capabilities, as the controller takes them: a mask, bit n for CAPABILITIES[n] (capabilities.h);
    # absent without any, so that the fingerprint of a display without them stays what it was.
    capabilities = capability_mask(block.get("capabilities", {}))
    if capabilities:
        settings["capabilities"] = capabilities
    auto = auto_brightness(block.get("capabilities", {}).get("light") or {})
    if auto:
        settings["auto_brightness"] = auto
    on_tap = (block.get("capabilities", {}).get("motion") or {}).get("on_tap")
    if on_tap:
        settings["tap_action"] = TAP_ACTIONS.index(on_tap)
    sound = block.get("capabilities", {}).get("sound")
    if sound is not None:
        settings.update(sound_rule(sound))
    absent = (block.get("capabilities", {}).get("presence") or {}).get("when_absent")
    if absent:
        after = absent["after"]
        settings["absent_off_ms"] = int(getattr(after, "total_milliseconds", after))
    project = str(block["project"])
    code = code_digest()
    text = json.dumps([project, settings, registers, [list(call) for call in calls], code], sort_keys=True)
    return Configuration(project, settings, registers, calls, f"{fnv1a(text):08x}", code)


NOTIFICATION_TYPES = ("info", "warning", "alert", "text")  # types.h, kNotificationTypeNames
TAP_ACTIONS = ("none", "next_effect")  # types.h, ControllerConfig::TapAction


def sound_rule(sound):
    """The sound capability's rule as the controller takes it (types.h): the mask of the notification types that sound
    (bit n for NOTIFICATION_TYPES[n]; all by default) and the quiet hours in minutes of the day, when there are some."""
    names = (sound or {}).get("notifications", NOTIFICATION_TYPES)
    rule = {"sound_notifications": sum(1 << NOTIFICATION_TYPES.index(name) for name in set(names))}
    quiet = (sound or {}).get("quiet_hours")
    if quiet:
        rule["quiet_from_min"] = quiet["from"]["hour"] * 60 + quiet["from"]["minute"]
        rule["quiet_to_min"] = quiet["to"]["hour"] * 60 + quiet["to"]["minute"]
    return rule


def auto_brightness(light):
    """The light capability's curve as the controller parses it (auto_brightness.h, parse_auto_brightness):
    "lux:percent,...;smoothing_ms;hysteresis;floor", percentages from 0 to 100; "" without a curve."""
    if not light.get("curve"):
        return ""

    def number(value):
        return f"{round(float(value), 3):g}"

    points = ",".join(f"{number(p['lux'])}:{number(p['brightness'] * 100)}" for p in light["curve"])
    smoothing = light["smoothing"]
    smoothing_ms = int(getattr(smoothing, "total_milliseconds", smoothing))
    return f"{points};{smoothing_ms};{number(light['hysteresis'] * 100)};{number(light['floor'] * 100)}"


LOGIC_SUFFIXES = (".c", ".cpp", ".h")


def code_dirs():
    """The component directories whose code draws the display: the core's (zilloscope*) and those of the components
    that bring types (all of them, after discover)."""
    discover()
    dirs = {path for path in Path(__file__).resolve().parent.parent.glob("zilloscope*") if path.is_dir()}
    for info in _TYPES.values():
        module = sys.modules.get(info.component)
        if module is not None and getattr(module, "__file__", None):
            dirs.add(Path(module.__file__).resolve().parent)
    return sorted(dirs, key=lambda path: path.name)


@functools.lru_cache(maxsize=None)
def code_digest():
    """Version of the code the pixels come from, in the fingerprint: a digest of the shared logic sources of the
    code_dirs (every C and C++ file but the ESPHome bindings, *_esphome.*), by component and file name, line endings
    ignored. The device and the simulator are built from the same files, so a changed screen or effect changes the
    fingerprint even when the YAML does not: the card's module URL (?v=<fingerprint>) changes with it, and a mirror
    built from older code can tell."""
    import hashlib

    digest = hashlib.sha256()
    for directory in code_dirs():
        for path in sorted(directory.iterdir()):
            if path.suffix not in LOGIC_SUFFIXES or "_esphome." in path.name or not path.is_file():
                continue
            digest.update(f"{directory.name}/{path.name}\0".encode())
            digest.update(path.read_bytes().replace(b"\r\n", b"\n"))
            digest.update(b"\0")
    return digest.hexdigest()[:16]


# ---- the catalog of the simulator page's test bench: every type the display's build knows, with its options

def option_kind(kind, **extra):
    """Marks a custom option validator for the test bench (e.g. option_kind("color")): its kind and hints."""

    def mark(validator):
        validator.zs_option = {"kind": kind, **extra}
        return validator

    return mark


def _describe_validator(validator):
    import voluptuous as vol
    from esphome.schema_extractors import SCHEMA_EXTRACT

    capability = getattr(validator, "zs_needs", None)
    if capability:
        return {**_describe_validator(validator.zs_inner), "needs": capability}
    marked = getattr(validator, "zs_option", None)
    if marked:
        return dict(marked)
    if validator is cv.boolean:
        return {"kind": "bool"}
    if isinstance(validator, vol.All):
        described = {"kind": "text"}
        for inner in validator.validators:
            if inner is cv.int_ or getattr(inner, "type", None) is int:
                described["kind"] = "int"
            elif inner is cv.float_ or getattr(inner, "type", None) is float:
                described["kind"] = "float"
            elif isinstance(inner, vol.Range):
                if inner.min is not None:
                    described["min"] = inner.min
                if inner.max is not None:
                    described["max"] = inner.max
        return described
    if validator is cv.int_:
        return {"kind": "int"}
    if validator is cv.float_:
        return {"kind": "float"}
    if callable(validator) and "one_of" in getattr(validator, "__qualname__", ""):
        try:
            values = validator(SCHEMA_EXTRACT)
        except Exception:  # noqa: BLE001 - not a one_of after all
            values = None
        if isinstance(values, (list, tuple)):
            return {"kind": "choice", "choices": [str(v) for v in values]}
    return {"kind": "text"}


def describe_options(schema):
    """The options of a type's schema: name, kind (bool, int, float, choice, color, text), bounds, choices, default;
    their values travel as text, as params.h reads them."""
    import voluptuous as vol

    options = []
    for key, validator in schema.schema.items():
        option = {"name": str(key), **_describe_validator(validator)}
        default = getattr(key, "default", vol.UNDEFINED)
        if default is not vol.UNDEFINED:
            option["default"] = _option_text(default() if callable(default) else default)
        options.append(option)
    return options


# The components discover() could not load, and why: said with a type that stays unknown (a mistake in a component's
# __init__.py would otherwise read as a wrong type name in the YAML).
_FAILED = {}


def discover():
    """Imports every component of the local external_components (the core's and the project's), so that all their
    types register: a YAML names types, not the components that bring them (auto_load adds those to the build). The
    test bench lists them all."""
    from esphome.components.external_components import get_sources
    from esphome.loader import get_component

    for source in get_sources():
        for init in sorted(Path(source.components_dir).glob("*/__init__.py")):
            component = init.parent.name
            try:
                get_component(component, exception=True)
                _FAILED.pop(component, None)
            except Exception as error:  # noqa: BLE001 - a component that does not load brings no type: kept to say
                _FAILED[component] = f"{type(error).__name__}: {error}"


def _domain(info):
    parts = info.component.split(".")
    return parts[2] if len(parts) == 3 and parts[:2] == ["esphome", "components"] else None


def auto_load(base, refs):
    """AUTO_LOAD of a component that uses types: `base`, plus the components that bring the types its validated
    configuration chooses (`refs(config)`: type_ref results). ESPHome calls it once the schemas are checked."""

    def load(config):
        loads = list(base)
        try:
            chosen = list(refs(config))
        except (KeyError, TypeError, AttributeError):
            return loads
        for ref in chosen:
            info = get(ref["kind"], ref["type"]) if isinstance(ref, dict) else None
            domain = _domain(info) if info else None
            if domain and domain not in loads:
                loads.append(domain)
        return loads

    return load


def _available(full):
    block = full["zilloscope"]
    width, height = int(block["width"]), int(block["height"])
    return {key: info for key, info in sorted(_TYPES.items()) if info.sizes.accepts(width, height)}


def lab_registers(full, identity):
    """Registration functions of the available types (discover) the YAML does not call: the
    simulator and its mirror call them for the test bench only, outside the configuration and its fingerprint."""
    extra = []
    for info in _available(full).values():
        if info.register not in identity.registers and info.register not in extra:
            extra.append(info.register)
    return extra


def catalog(full, identity):
    """The test bench's catalog (tools/gen_config.py, config.json): every available type that accepts the display's
    size (the YAML's and those of its components it does not use: lab_registers), with its options, and what the
    YAML configured."""
    block = full["zilloscope"]
    types = {"effects": {}, "screens": {}, "notifications": {}, "views": {}}
    for (kind, name), info in _available(full).items():
        entry = {"options": describe_options(info.schema)}
        if kind == KIND_EFFECT:
            if info.capabilities:
                entry["capabilities"] = dict(sorted(info.capabilities.items()))
            types["effects"][name] = entry
        elif kind == KIND_SCREEN:
            types["screens"][name] = {**entry, "slots": list(info.slots)}
        elif kind == KIND_NOTIFICATION:
            types["notifications"][name] = entry
        elif kind.startswith("view."):
            types["views"].setdefault(kind[len("view."):], {})[name] = entry
    modes = []
    for mode in full.get("zilloscope_mode", []):
        info = mode_platform(mode["platform"])
        platform_params = dict(info.params(mode) if info.params else {})
        view = mode.get("view")
        modes.append({"name": mode["name"], "type": info.mode_type, "params": platform_params,
                      "view": {"type": view["type"], "options": dict(view["options"])} if view else None})
    configured = {
        "screens": [{"slot": slot, "type": ref["type"], "params": dict(ref["options"])}
                    for slot, ref in block["screens"].items()],
        "modes": modes,
        "effects": [{"name": e["name"], "type": e["effect"]["type"], "params": dict(e["effect"]["options"])}
                    for e in full.get("zilloscope_effects", [])],
    }
    return {**types, "configured": configured}
