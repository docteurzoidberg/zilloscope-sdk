"""Zilloscope core: ESPHome binding of the shared controller (controller.h).

The device's YAML chooses a screen for every slot (all of them: the core has none), its modes (zilloscope_mode:
platforms, zilloscope_mode_*) and its effects (zilloscope_effects:). The types come from the project's components,
registered in registry.py; the same resolved configuration is read by the simulator and the mirrors
(tools/gen_config.py), so that they draw the same pixels.

Services are registered by the binding from the shared table (services.cpp) through CustomAPIDevice, and Home
Assistant states are read the same way, hence the two api: options required below.

Stream mode: the component receives E1.31 itself (UDP 5568, unicast; do not add ESPHome's e131 component, which
would take the same port). The first universe is e131_universe; a frame of width x height takes one universe per
170 lights.
"""
import logging
import re
import unicodedata

import esphome.codegen as cg
from esphome.components import button, display, light, number, select, switch, text, text_sensor, time
import esphome.config_validation as cv
from esphome.const import (
    CONF_BRIGHTNESS,
    CONF_DISPLAY_ID,
    CONF_HEIGHT,
    CONF_ID,
    CONF_NAME,
    CONF_PLATFORM,
    CONF_TIME_ID,
    CONF_WIDTH,
    UNIT_PERCENT,
)
from esphome.core import CORE
from esphome.coroutine import CoroPriority, coroutine_with_priority
import esphome.final_validate as fv

from . import registry

CODEOWNERS = []
DEPENDENCIES = ["api", "display", "network"]
# Plus the components that bring the chosen screens (registry.auto_load).
AUTO_LOAD = registry.auto_load(
    ["zilloscope_gfx", "zilloscope_fx", "zilloscope_fonts", "socket", "text_sensor", "number", "switch", "text",
     "button", "select"],
    lambda config: config["screens"].values(),
)

CONF_ZILLOSCOPE_ID = "zilloscope_id"
CONF_CAPABILITIES = "capabilities"
CONF_SCREENS = "screens"
CONF_PROJECT = "project"
CONF_DEFAULT_MODE = "default_mode"
CONF_SPLASH = "splash"
CONF_OTA_LIGHT_ID = "ota_light_id"
CONF_WAITING_MIN_MS = "waiting_min_ms"
CONF_SEED = "seed"
CONF_E131_UNIVERSE = "e131_universe"
CONF_FULL_WHITE_WATTS = "full_white_watts"
CONF_POWER_GAMMA = "power_gamma"
CONF_MAX_WATTS = "max_watts"
CONF_EFFECT_TIMING = "effect_timing"
CONF_MODE_SENSOR = "mode_sensor"
CONF_EFFECT_SENSOR = "effect_sensor"
CONF_DISPLAY_STATE_SENSOR = "display_state_sensor"
CONF_DISPLAY_NOTIFICATION_SENSOR = "display_notification_sensor"
CONF_MAX_BRIGHTNESS = "max_brightness"
CONF_BRIGHTNESS_NUMBER = "brightness_number"
CONF_DISPLAY_SWITCH = "display_switch"
CONF_NOTIFICATION_TEXT = "notification_text"
CONF_NOTIFICATION_BUTTON = "notification_button"
CONF_NOTIFICATION_TYPE = "notification_type"
# Buttons calling a service without arguments, by option: the service.
SERVICE_BUTTONS = {
    "mode_next_button": ("mode_next", "mdi:skip-next"),
    "mode_prev_button": ("mode_prev", "mdi:skip-previous"),
    "next_effect_button": ("next_effect", "mdi:skip-forward"),
    "previous_effect_button": ("previous_effect", "mdi:skip-backward"),
}
# The core's Home Assistant entities, by option of the zilloscope: block: their platform. The simulator announces the
# same ones: tools/gen_config.py gives it those the YAML declares, sim/port/sim.cpp's g_entities knows them all
# (tests/tools/test_core_tables.py).
ENTITIES = {
    "mode_sensor": "text_sensor",
    "effect_sensor": "text_sensor",
    "display_state_sensor": "text_sensor",
    "display_notification_sensor": "text_sensor",
    "brightness_number": "number",
    "display_switch": "switch",
    "notification_text": "text",
    "notification_type": "select",
    "notification_button": "button",
    "mode_next_button": "button",
    "mode_prev_button": "button",
    "next_effect_button": "button",
    "previous_effect_button": "button",
}
# Same names and order as kNotificationTypeNames (types.h; tests/tools/test_core_tables.py).
NOTIFICATION_TYPES = ["info", "warning", "alert", "text"]

# Same names and order as Slot (screen.h, kSlotNames), and the notification slot (tests/tools/test_core_tables.py).
SLOTS = ["splash", "waiting", "ota", "stream_waiting", "stream_remote", "offline"]
NOTIFICATION_SLOT = "notification"

# Namespace of the binding. Not "zilloscope": the shared code owns ::zilloscope, and main.cpp has
# "using namespace esphome".
zilloscope_ns = cg.esphome_ns.namespace("zilloscope_esphome")
ZilloscopeComponent = zilloscope_ns.class_("ZilloscopeComponent", cg.Component)
BrightnessNumber = zilloscope_ns.class_("BrightnessNumber", number.Number, cg.Parented.template(ZilloscopeComponent))
DisplaySwitch = zilloscope_ns.class_("DisplaySwitch", switch.Switch, cg.Parented.template(ZilloscopeComponent))
NotificationText = zilloscope_ns.class_("NotificationText", text.Text)
NotificationTypeSelect = zilloscope_ns.class_("NotificationTypeSelect", select.Select)
NotificationButton = zilloscope_ns.class_(
    "NotificationButton", button.Button, cg.Parented.template(ZilloscopeComponent)
)
ServiceButton = zilloscope_ns.class_("ServiceButton", button.Button, cg.Parented.template(ZilloscopeComponent))

_NAME = re.compile(r"^[a-z0-9_]{1,24}$")
RESERVED_NAMES = ("stream", "none")


def project_name(value):
    """Name of a display (projects/<project>), in the display state and the mirror module's address."""
    value = cv.string_strict(value)
    if not _NAME.match(value):
        raise cv.Invalid(f"'{value}': lowercase letters, digits and '_' only, 24 at most")
    return value


def item_name(value):
    """Name of a mode or an effect, seen by Home Assistant (services, sensors) and in the display state."""
    value = cv.string_strict(value)
    if not _NAME.match(value):
        raise cv.Invalid(f"'{value}': lowercase letters, digits and '_' only, 24 at most")
    if value in RESERVED_NAMES:
        raise cv.Invalid(f"'{value}' is reserved")
    return value


CONF_CURVE = "curve"
CONF_LUX = "lux"
CONF_SMOOTHING = "smoothing"
CONF_HYSTERESIS = "hysteresis"
CONF_FLOOR = "floor"


def _increasing_lux(points):
    luxes = [point[CONF_LUX] for point in points]
    if any(b <= a for a, b in zip(luxes, luxes[1:])):
        raise cv.Invalid("the curve's points go by increasing lux")
    return points


# The light capability's automatic brightness (auto_brightness.h): with a curve, the illuminance sets the brightness,
# Home Assistant's Brightness number its ceiling.
LIGHT_OPTIONS = cv.Schema(
    {
        cv.Optional(CONF_CURVE): cv.All(
            cv.ensure_list(
                cv.Schema({cv.Required(CONF_LUX): cv.float_range(min=0), cv.Required(CONF_BRIGHTNESS): cv.percentage})
            ),
            cv.Length(min=1, max=8),
            _increasing_lux,
        ),
        cv.Optional(CONF_SMOOTHING, default="10s"): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_HYSTERESIS, default="5%"): cv.percentage,
        cv.Optional(CONF_FLOOR, default="0%"): cv.percentage,
    }
)

CONF_WHEN_ABSENT = "when_absent"
CONF_AFTER = "after"
CONF_ACTION = "action"

# The presence capability's rule (controller.h, absent_off): dark after that long without anyone, lit again when
# someone comes back (not after a switch off by hand). screen_off is its only action yet.
PRESENCE_OPTIONS = cv.Schema(
    {
        cv.Optional(CONF_WHEN_ABSENT): cv.Schema(
            {
                cv.Required(CONF_AFTER): cv.All(
                    cv.positive_time_period_milliseconds, cv.Range(min=cv.TimePeriod(seconds=1))
                ),
                cv.Optional(CONF_ACTION, default="screen_off"): cv.one_of("screen_off", lower=True),
            }
        ),
    }
)

CONF_NOTIFICATIONS = "notifications"
CONF_QUIET_HOURS = "quiet_hours"

# The sound capability's rule (controller.cpp, show_next_notification_): the notification types that sound (all by
# default), never during the quiet hours. What each one plays is the device's (zilloscope_sound, hardware YAML).
SOUND_OPTIONS = cv.Schema(
    {
        cv.Optional(CONF_NOTIFICATIONS, default=NOTIFICATION_TYPES): cv.ensure_list(
            cv.one_of(*NOTIFICATION_TYPES, lower=True)
        ),
        cv.Optional(CONF_QUIET_HOURS): cv.Schema(
            {cv.Required("from"): cv.time_of_day, cv.Required("to"): cv.time_of_day}
        ),
    }
)

CONF_ON_TAP = "on_tap"

# The motion capability's action on a tap on the frame (the controller, at the step it is seen): next_effect, in the
# effects mode. The tap itself is the device's to sense (zilloscope_motion, hardware YAML).
MOTION_OPTIONS = cv.Schema({cv.Optional(CONF_ON_TAP): cv.one_of(*registry.TAP_ACTIONS[1:], lower=True)})

# Each capability's options; {} for one without any (`motion: {}`, or `motion:` alone)
CAPABILITY_OPTIONS = {
    "light": LIGHT_OPTIONS,
    "motion": MOTION_OPTIONS,
    "presence": PRESENCE_OPTIONS,
    "sound": SOUND_OPTIONS,
}


def _capability_options(capability):
    schema = CAPABILITY_OPTIONS.get(capability, cv.Schema({}))
    return lambda value: schema({} if value is None else value)


# The capabilities the display enables (registry.CAPABILITIES), each with its options: shared with the simulator and
# the mirrors (in the fingerprint). The device binds each one to its hardware in its own YAML.
CAPABILITIES_SCHEMA = cv.Schema(
    {cv.Optional(capability): _capability_options(capability) for capability in registry.CAPABILITIES}
)

SCREENS_SCHEMA = cv.Schema(
    {
        **{cv.Required(slot): registry.type_ref(registry.KIND_SCREEN, slot=slot) for slot in SLOTS},
        cv.Required(NOTIFICATION_SLOT): registry.type_ref(registry.KIND_NOTIFICATION),
    }
)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(ZilloscopeComponent),
            # The display's name, shared by its devices, its simulator and its mirror module (/local/zilloscope/
            # <project>.js): published in the display state, with the fingerprint of the configuration.
            cv.Required(CONF_PROJECT): project_name,
            cv.Required(CONF_DISPLAY_ID): cv.use_id(display.Display),
            # The display size the screens and effects are drawn for, checked against their types.
            cv.Required(CONF_WIDTH): cv.int_range(min=1, max=1024),
            cv.Required(CONF_HEIGHT): cv.int_range(min=1, max=1024),
            cv.Optional(CONF_TIME_ID): cv.use_id(time.RealTimeClock),
            # Every slot, all required: a missing screen refuses the configuration.
            cv.Required(CONF_SCREENS): SCREENS_SCHEMA,
            # Optional hardware functions, enabled at build time: an effect that requires one, or an option that needs
            # one, is refused without it.
            cv.Optional(CONF_CAPABILITIES, default={}): CAPABILITIES_SCHEMA,
            # Omitted: the first mode.
            cv.Optional(CONF_DEFAULT_MODE): item_name,
            # At power-on the splash plays whole, then the waiting screen while the time is missing (Wi-Fi or
            # Home Assistant not ready). false: no splash (its screen is still declared).
            cv.Optional(CONF_SPLASH, default=True): cv.boolean,
            # The addressable light behind the display (ESP32): during an OTA, the OTA screen is pushed to it from a
            # task on the other core, the progress smoothed; without it, the screen is drawn at each progress callback
            # (about once per second). Sets CONFIG_RMT_TX_ISR_CACHE_SAFE: frames sent while the flash is written
            # would otherwise come out garbled.
            cv.Optional(CONF_OTA_LIGHT_ID): cv.All(cv.only_on_esp32, cv.use_id(light.AddressableLightState)),
            # Without a splash: the waiting screen's shortest time.
            cv.Optional(CONF_WAITING_MIN_MS, default=3000): cv.positive_int,
            # With the start step of each scene, fixes every random draw: shared with the mirrors.
            cv.Optional(CONF_SEED, default=0x4D5A4C4F): cv.hex_uint32_t,
            # Stream mode: first E1.31 universe, as the senders and the relay use it.
            cv.Optional(CONF_E131_UNIVERSE, default=1): cv.int_range(min=1, max=63999),
            # Estimated power of a full white frame at full brightness (0: no estimate).
            cv.Optional(CONF_FULL_WHITE_WATTS, default=0): cv.positive_float,
            # For that estimate, what the LED driver does to a frame: its gamma (1: none), and the most it lets the
            # display draw, in watts (a current cap; 0: none).
            cv.Optional(CONF_POWER_GAMMA, default=1.0): cv.float_range(min=0.1, max=5.0),
            cv.Optional(CONF_MAX_WATTS, default=0): cv.positive_float,
            # A measurement build: the running effect's render times in the log every 10 s (tools/measure_effects.py).
            # The device only: not a setting the mirrors share, so the fingerprint does not change.
            cv.Optional(CONF_EFFECT_TIMING, default=False): cv.boolean,
            cv.Optional(CONF_MODE_SENSOR): text_sensor.text_sensor_schema(icon="mdi:view-carousel"),
            cv.Optional(CONF_EFFECT_SENSOR): text_sensor.text_sensor_schema(icon="mdi:auto-fix"),
            cv.Optional(CONF_DISPLAY_STATE_SENSOR): text_sensor.text_sensor_schema(
                icon="mdi:monitor-eye", entity_category="diagnostic"
            ),
            cv.Optional(CONF_DISPLAY_NOTIFICATION_SENSOR): text_sensor.text_sensor_schema(
                icon="mdi:message-text", entity_category="diagnostic"
            ),
            # Panel brightness at 100 % in Home Assistant (100 % = 255, the driver's maximum).
            cv.Optional(CONF_MAX_BRIGHTNESS, default="100%"): cv.All(cv.percentage, cv.Range(min=0.01)),
            # 0..100 % of max_brightness. Only the panels change: the mirrors stay as they are, black at 0 %.
            cv.Optional(CONF_BRIGHTNESS_NUMBER): number.number_schema(
                BrightnessNumber, icon="mdi:brightness-6", unit_of_measurement=UNIT_PERCENT
            ),
            # Display power, for the device, the simulator and the mirrors (black when off).
            cv.Optional(CONF_DISPLAY_SWITCH): switch.switch_schema(
                DisplaySwitch, icon="mdi:monitor", default_restore_mode="RESTORE_DEFAULT_ON"
            ),
            # Text and type of the next notification, sent only by notification_button.
            cv.Optional(CONF_NOTIFICATION_TEXT): text.text_schema(
                NotificationText, icon="mdi:message-text-outline", mode="TEXT"
            ),
            cv.Optional(CONF_NOTIFICATION_TYPE): select.select_schema(
                NotificationTypeSelect, icon="mdi:message-alert-outline"
            ),
            cv.Optional(CONF_NOTIFICATION_BUTTON): button.button_schema(
                NotificationButton, icon="mdi:message-arrow-right"
            ),
            # Next or previous mode or effect, as the services of the same names.
            **{
                cv.Optional(key): button.button_schema(ServiceButton, icon=icon)
                for key, (_, icon) in SERVICE_BUTTONS.items()
            },
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.has_none_or_all_keys(CONF_NOTIFICATION_TEXT, CONF_NOTIFICATION_TYPE, CONF_NOTIFICATION_BUTTON),
)


_LOGGER = logging.getLogger(__name__)

# The Home Assistant card finds a display's sensors by the end of their entity ids, made from these sensors' names:
# <device>_display_state and <device>_display_notification (web/card/entities.ts). It also knows the state sensor by
# what it holds while the device is online, and the notification sensor by its default icon; a card can be given
# both (entity, notification_entity).
SENSOR_NAMES = {
    CONF_DISPLAY_STATE_SENSOR: ("Display state", "display_state", "entity"),
    CONF_DISPLAY_NOTIFICATION_SENSOR: ("Display notification", "display_notification", "notification_entity"),
}


def entity_slug(name):
    """The end of an entity id Home Assistant makes from a name: accents dropped, lowercase, '_' between words."""
    text = "".join(c for c in unicodedata.normalize("NFD", str(name)) if not unicodedata.combining(c))
    return re.sub(r"[^a-z0-9]+", "_", text.lower()).strip("_")


def sensor_name_warnings(config):
    """What to tell about the display's sensors named otherwise than the card expects."""
    warnings = []
    for key, (default, wanted, option) in SENSOR_NAMES.items():
        name = config.get(key, {}).get(CONF_NAME)
        if name and entity_slug(name) != wanted:
            warnings.append(
                f"{key}: named '{name}', its entity id ends in _{entity_slug(name)}, not _{wanted}: the card may not "
                f"find it (name it '{default}', or give the card its entity id with the option {option})"
            )
    return warnings


def _final_validate(config):
    full = fv.full_config.get()
    api = full.get("api", {})
    missing = [key for key in ("custom_services", "homeassistant_states") if not api.get(key)]
    if missing:
        raise cv.Invalid(f"zilloscope needs 'api:' with {', '.join(k + ': true' for k in missing)}")

    width, height = config[CONF_WIDTH], config[CONF_HEIGHT]
    size = _display_size(full, config[CONF_DISPLAY_ID])
    if size is not None and size != (width, height):
        raise cv.Invalid(f"width x height is {width} x {height}, the display is {size[0]} x {size[1]}")
    for slot, ref in config[CONF_SCREENS].items():
        registry.check_size(ref, width, height, f"screens: {slot}")

    modes = full.get("zilloscope_mode", [])
    if not modes:
        raise cv.Invalid("zilloscope needs at least one mode (zilloscope_mode:)")
    names = [mode["name"] for mode in modes]
    for mode in modes:
        if names.count(mode["name"]) > 1:
            raise cv.Invalid(f"mode name '{mode['name']}' used twice")
        if "view" in mode:
            registry.check_size(mode["view"], width, height, f"mode {mode['name']}: view")
        if registry.mode_platform(mode[CONF_PLATFORM]) is not None:
            try:
                registry.mode_params(mode[CONF_PLATFORM], mode)
            except cv.Invalid as error:
                raise cv.Invalid(f"mode {mode['name']}: {error.msg}") from error
    if CONF_DEFAULT_MODE in config and config[CONF_DEFAULT_MODE] not in names:
        raise cv.Invalid(f"default_mode '{config[CONF_DEFAULT_MODE]}' is not a mode ({', '.join(names)})")

    effects = full.get("zilloscope_effects", [])
    effect_names = [effect["name"] for effect in effects]
    capabilities = config[CONF_CAPABILITIES]
    for effect in effects:
        if effect_names.count(effect["name"]) > 1:
            raise cv.Invalid(f"effect name '{effect['name']}' used twice")
        registry.check_size(effect["effect"], width, height, f"effect {effect['name']}")
        registry.check_capabilities(effect["effect"], capabilities, f"effect {effect['name']}")
    if effects and not any(mode[CONF_PLATFORM] == "zilloscope_mode_effects" for mode in modes):
        raise cv.Invalid("effects are declared but no mode shows them (platform: zilloscope_mode_effects)")
    for warning in sensor_name_warnings(config):
        _LOGGER.warning(warning)
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


@coroutine_with_priority(CoroPriority.LATE)
async def _blocks_in_psram():
    """With PSRAM (psram: in the YAML), blocks of 16 KB and more from malloc and new go there: the core's frames (a
    canvas of 192 x 64 is 36 KB), the larger effects, the frame's copy for the panels. ESPHome's psram component lets
    only what asks for PSRAM use it; the internal RAM, shared with the drivers, Wi-Fi and audio, then runs out (an
    effect of ~20 KB failed to start on Megazillo's board). The small blocks stay internal, 32 KB of it kept for DMA
    and the drivers. After psram's own options (CoroPriority.LATE), which it replaces."""
    from esphome.components.esp32 import add_idf_sdkconfig_option

    add_idf_sdkconfig_option("CONFIG_SPIRAM_USE_CAPS_ALLOC", False)
    add_idf_sdkconfig_option("CONFIG_SPIRAM_USE_MALLOC", True)
    add_idf_sdkconfig_option("CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL", 16384)
    add_idf_sdkconfig_option("CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL", 32768)


async def to_code(config):
    if "psram" in CORE.config:
        CORE.add_job(_blocks_in_psram)
    # No fused multiply-add: the ESP32's FPU has one, WebAssembly not; without it the device computes the effects'
    # floats bit for bit like its simulator and mirrors (which are built with the same flag, CMakeLists.txt). A C++
    # flag: the native ESP-IDF build drops general build flags other than -D, -W and -Wl, (all this code is C++).
    cg.add_cxx_build_flag("-ffp-contract=off")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    # The settings as the simulator and the mirrors get them (registry.configuration, tools/gen_config.py): one
    # source for the device and them.
    identity = registry.configuration(CORE.config)
    settings = identity.settings
    cg.add(var.set_size(settings["width"], settings["height"]))
    cg.add(var.set_default_mode(settings["default_mode"]))
    cg.add(var.set_splash(settings["splash"]))
    cg.add(var.set_waiting_min_ms(settings["waiting_min_ms"]))
    cg.add(var.set_seed(settings["seed"]))
    cg.add(var.set_e131_universe(settings["e131_universe"]))
    cg.add(var.set_full_white_watts(settings["full_white_watts"]))
    cg.add(var.set_power_gamma(settings["power_gamma"]))
    cg.add(var.set_max_watts(settings["max_watts"]))
    cg.add(var.set_max_brightness(settings["max_brightness"]))
    cg.add(var.set_capabilities(settings.get("capabilities", 0)))
    cg.add(var.set_auto_brightness(settings.get("auto_brightness", "")))
    cg.add(var.set_absent_off_ms(settings.get("absent_off_ms", 0)))
    cg.add(var.set_tap_action(settings.get("tap_action", 0)))
    cg.add(
        var.set_sound_rule(
            settings.get("sound_notifications", 0), settings.get("quiet_from_min", -1), settings.get("quiet_to_min", -1)
        )
    )
    cg.add(var.set_identity(identity.project, identity.fingerprint))
    if config[CONF_EFFECT_TIMING]:
        cg.add(var.set_effect_timing(True))
    if "ota" in CORE.loaded_integrations:
        from esphome.components import ota

        ota.request_ota_state_listeners()  # the OTA screen (zilloscope_esphome.h)
    if CONF_OTA_LIGHT_ID in config:
        cg.add_define("USE_ZILLOSCOPE_OTA_LIGHT")
        cg.add(var.set_ota_light(await cg.get_variable(config[CONF_OTA_LIGHT_ID])))
        if CORE.is_esp32:
            from esphome.components.esp32 import add_idf_sdkconfig_option

            add_idf_sdkconfig_option("CONFIG_RMT_TX_ISR_CACHE_SAFE", True)
    registry.emit_register_function(var, "zilloscope::zilloscope_register")
    for slot, ref in config[CONF_SCREENS].items():
        registry.emit_register(var, ref["kind"], ref["type"])
        cg.add(var.set_screen(slot, ref["type"], registry.params_expression(ref["options"])))

    cg.add(var.set_display(await cg.get_variable(config[CONF_DISPLAY_ID])))
    if CONF_TIME_ID in config:
        cg.add(var.set_time(await cg.get_variable(config[CONF_TIME_ID])))
    if CONF_MODE_SENSOR in config:
        cg.add(var.set_mode_sensor(await text_sensor.new_text_sensor(config[CONF_MODE_SENSOR])))
    if CONF_EFFECT_SENSOR in config:
        cg.add(var.set_effect_sensor(await text_sensor.new_text_sensor(config[CONF_EFFECT_SENSOR])))
    if CONF_DISPLAY_STATE_SENSOR in config:
        sensor = await text_sensor.new_text_sensor(config[CONF_DISPLAY_STATE_SENSOR])
        cg.add(var.set_display_state_sensor(sensor))
    if CONF_DISPLAY_NOTIFICATION_SENSOR in config:
        sensor = await text_sensor.new_text_sensor(config[CONF_DISPLAY_NOTIFICATION_SENSOR])
        cg.add(var.set_display_notification_sensor(sensor))
    if _display_platform(config[CONF_DISPLAY_ID]) == "hub75":
        matrix = await cg.get_variable(config[CONF_DISPLAY_ID])
        cg.add(var.set_brightness_writer(cg.RawExpression(f"[](uint8_t b) {{ {matrix}->set_brightness(b); }}")))
    if CONF_BRIGHTNESS_NUMBER in config:
        entity = await number.new_number(config[CONF_BRIGHTNESS_NUMBER], min_value=0, max_value=100, step=1)
        await cg.register_parented(entity, var)
        cg.add(var.set_brightness_number(entity))
    if CONF_DISPLAY_SWITCH in config:
        entity = await switch.new_switch(config[CONF_DISPLAY_SWITCH])
        await cg.register_parented(entity, var)
        cg.add(var.set_display_switch(entity))
    if CONF_NOTIFICATION_TEXT in config:
        entity = await text.new_text(config[CONF_NOTIFICATION_TEXT], max_length=255)
        cg.add(var.set_notification_text(entity))
        entity = await button.new_button(config[CONF_NOTIFICATION_BUTTON])
        await cg.register_parented(entity, var)
        entity = await select.new_select(config[CONF_NOTIFICATION_TYPE], options=NOTIFICATION_TYPES)
        cg.add(var.set_notification_type(entity))
    for key, (service, _) in SERVICE_BUTTONS.items():
        if key in config:
            entity = await button.new_button(config[key])
            await cg.register_parented(entity, var)
            cg.add(entity.set_service(service))


def _display_entry(full, display_id):
    for entry in full.get("display", []):
        if entry.get(CONF_ID) is not None and entry[CONF_ID].id == display_id.id:
            return entry
    return None


def _display_size(full, display_id):
    """Size of the display when its platform states it plainly (addressable_light: width, height)."""
    entry = _display_entry(full, display_id)
    if entry is not None and entry.get(CONF_PLATFORM) == "addressable_light":
        return entry[CONF_WIDTH], entry[CONF_HEIGHT]
    return None


def _display_platform(display_id):
    entry = _display_entry(CORE.config, display_id)
    return entry.get(CONF_PLATFORM) if entry is not None else None
