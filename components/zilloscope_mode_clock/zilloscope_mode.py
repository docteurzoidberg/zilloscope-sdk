from esphome.components.zilloscope_mode import add_mode, mode_schema

DEPENDENCIES = ["zilloscope", "time"]

CONFIG_SCHEMA = mode_schema("clock")


async def to_code(config):
    await add_mode(config, "clock", "zilloscope::zilloscope_mode_clock_register")
