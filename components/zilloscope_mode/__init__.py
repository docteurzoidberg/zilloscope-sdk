"""Modes of a zilloscope display, one platform each (zilloscope_mode_clock, zilloscope_mode_weather,
zilloscope_mode_effects, or a project's own). Every mode has a name, seen by Home Assistant, distinct from its type;
a mode that draws something has a view, brought by the project.

    zilloscope_mode:
      - platform: zilloscope_mode_clock
        name: time
        view: zillominee_clock
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_NAME, CONF_PLATFORM

from esphome.components.zilloscope import CONF_ZILLOSCOPE_ID, ZilloscopeComponent, item_name, registry

CODEOWNERS = []
IS_PLATFORM_COMPONENT = True
DEPENDENCIES = ["zilloscope"]
# The components that bring the modes' views (registry.auto_load).
AUTO_LOAD = registry.auto_load([], lambda config: [mode["view"] for mode in config if "view" in mode])

CONF_VIEW = "view"

MODE_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_ZILLOSCOPE_ID): cv.use_id(ZilloscopeComponent),
        cv.Required(CONF_NAME): item_name,
    }
)


def mode_schema(mode_type, extra=None):
    """Schema of a mode platform whose drawing is a view of the project (registry.register_view(mode_type, ...))."""
    schema = MODE_SCHEMA.extend({cv.Required(CONF_VIEW): registry.type_ref(registry.view_kind(mode_type))})
    return schema.extend(extra or {})


def platform_name(module_name):
    """The platform of a zilloscope_mode.py module: its component's name."""
    return module_name.split(".")[-2]


async def add_mode(config):
    """Generated code: registers the mode's type and its view, then adds the mode (registry.mode_platform)."""
    core = await cg.get_variable(config[CONF_ZILLOSCOPE_ID])
    info = registry.mode_platform(config[CONF_PLATFORM])
    registry.emit_register_function(core, info.register)
    if CONF_VIEW in config:
        registry.emit_register(core, config[CONF_VIEW]["kind"], config[CONF_VIEW]["type"])
    params = registry.mode_params(config[CONF_PLATFORM], config)
    cg.add(core.add_mode(config[CONF_NAME], info.mode_type, registry.params_expression(params)))
