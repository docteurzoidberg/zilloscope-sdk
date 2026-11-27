from esphome.components.zilloscope_mode import MODE_SCHEMA, add_mode

DEPENDENCIES = ["zilloscope"]

CONFIG_SCHEMA = MODE_SCHEMA


async def to_code(config):
    await add_mode(config, "effects", "zilloscope::zilloscope_register")
