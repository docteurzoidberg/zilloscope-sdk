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
from esphome.const import CONF_NAME

from esphome.components.zilloscope import CONF_ZILLOSCOPE_ID, ZilloscopeComponent, item_name, registry

CODEOWNERS = []
IS_PLATFORM_COMPONENT = True
DEPENDENCIES = ["zilloscope"]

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


async def add_mode(config, mode_type, register, params=None):
    """Generated code: registers the mode's type (C++ function `register`) and its view, then adds the mode."""
    core = await cg.get_variable(config[CONF_ZILLOSCOPE_ID])
    registry.emit_register_function(core, register)
    params = dict(params or {})
    if CONF_VIEW in config:
        view = config[CONF_VIEW]
        registry.emit_register(core, view["kind"], view["type"])
        params.update(view["options"])
        params[CONF_VIEW] = view["type"]
    cg.add(core.add_mode(config[CONF_NAME], mode_type, registry.params_expression(params)))
