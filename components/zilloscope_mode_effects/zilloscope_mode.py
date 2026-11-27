from esphome.components.zilloscope import registry
from esphome.components.zilloscope_mode import MODE_SCHEMA, add_mode, platform_name

DEPENDENCIES = ["zilloscope"]

registry.register_mode_platform(platform_name(__name__), "effects", "zilloscope::zilloscope_register")

CONFIG_SCHEMA = MODE_SCHEMA


async def to_code(config):
    await add_mode(config)
