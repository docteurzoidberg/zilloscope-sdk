from esphome.components.zilloscope import registry
from esphome.components.zilloscope_mode import MODE_SCHEMA, add_mode, platform_name

DEPENDENCIES = ["zilloscope"]
# The drawing operations (zilloscope_paint/paint.h).
AUTO_LOAD = ["zilloscope_paint"]

registry.register_mode_platform(platform_name(__name__), "paint", "zilloscope::zilloscope_mode_paint_register")

CONFIG_SCHEMA = MODE_SCHEMA


async def to_code(config):
    await add_mode(config)
