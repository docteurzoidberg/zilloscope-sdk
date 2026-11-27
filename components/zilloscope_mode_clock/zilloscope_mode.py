from esphome.components.zilloscope import registry
from esphome.components.zilloscope_mode import add_mode, mode_schema, platform_name

DEPENDENCIES = ["zilloscope", "time"]

registry.register_mode_platform(platform_name(__name__), "clock", "zilloscope::zilloscope_mode_clock_register")

CONFIG_SCHEMA = mode_schema("clock")


async def to_code(config):
    await add_mode(config)
