"""The paint extension of the zilloscope core (PLAN-EXTENSIONS, EX12): drawing on the display from its web page, and
showing the images it keeps. Compiled by its block in the shared YAML, with a mode of platform zilloscope_mode_paint
(its place among the modes) and the web channel (zilloscope_web):

    zilloscope_mode:
      - platform: zilloscope_mode_paint
        name: paint
    zilloscope_paint:
      clear_button: { name: Clear drawing }
      image_count_sensor: { name: Paint images }
    zilloscope_web:
      storage: 512KB      # optional: the images kept on the display (paint_show), and a memory card with sd

It brings:
- the paint mode (paint_mode.h), which shows the drawing the display keeps, until it restarts;
- the paint feature of the web channel (paint_feature.h) and the Paint tab of the display's page;
- Home Assistant's entities, each declared by its key in the block: clear_button (the drawing cleared) and
  image_count_sensor (the images kept, of the volumes there); services paint_clear and paint_show(name) (the newest
  image of that name, drawn and shown: the display switches to the paint mode);
- the drawing operations (paint.h), their binary format and their rasterization on a Canvas. The same rules are
  written in TypeScript for the page (web/common/paint.ts): both are checked against tests/paint/vectors.txt, so that
  what the page shows while drawing is what the display shows.
"""
import esphome.codegen as cg
from esphome.components import zilloscope
from esphome.components.zilloscope import registry
from esphome.components.zilloscope_web import ZilloscopeWebComponent
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.const import CONF_ID

CODEOWNERS = []
DEPENDENCIES = ["zilloscope", "zilloscope_web"]
AUTO_LOAD = ["zilloscope_gfx"]

CONF_ZILLOSCOPE_WEB_ID = "zilloscope_web_id"
MODE_PLATFORM = "zilloscope_mode_paint"

EXTENSION = registry.register_extension(
    "paint",
    register="zilloscope::paint_extension_register",
    entities=(
        registry.Entity("clear_button", "button", icon="mdi:eraser"),
        registry.Entity("image_count_sensor", "sensor", icon="mdi:image-multiple"),
    ),
    services=(registry.Service("paint_clear", ()), registry.Service("paint_show", (("name", "string"),))),
    tab=registry.Tab("Paint", "Draw on the display, keep and show images", module="paint.js", view="zs-paint"),
    component=__name__,
)

zilloscope_paint_esphome_ns = cg.esphome_ns.namespace("zilloscope_paint_esphome")
ZilloscopePaintComponent = zilloscope_paint_esphome_ns.class_("ZilloscopePaintComponent", cg.Component)

CONFIG_SCHEMA = registry.extension_schema(EXTENSION).extend({
    cv.GenerateID(): cv.declare_id(ZilloscopePaintComponent),
    cv.GenerateID(zilloscope.CONF_ZILLOSCOPE_ID): cv.use_id(zilloscope.ZilloscopeComponent),
    cv.GenerateID(CONF_ZILLOSCOPE_WEB_ID): cv.use_id(ZilloscopeWebComponent),
}).extend(cv.COMPONENT_SCHEMA)


def _final_validate(config):
    modes = fv.full_config.get().get("zilloscope_mode", [])
    if not any(mode.get("platform") == MODE_PLATFORM for mode in modes):
        raise cv.Invalid(f"zilloscope_paint needs a mode of platform {MODE_PLATFORM} (zilloscope_mode), its place "
                         f"among the modes")


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    """The core registers and adds the extension, and makes its entities and services; here, the paint feature of the
    web channel, attached at setup and updated in the loop (paint_esphome.h)."""
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_parent(await cg.get_variable(config[zilloscope.CONF_ZILLOSCOPE_ID])))
    cg.add(var.set_web(await cg.get_variable(config[CONF_ZILLOSCOPE_WEB_ID])))
