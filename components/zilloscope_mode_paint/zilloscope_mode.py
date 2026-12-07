from esphome.components.zilloscope import registry
from esphome.components.zilloscope_mode import MODE_SCHEMA, add_mode, platform_name

DEPENDENCIES = ["zilloscope"]

# Its code is the paint extension's (zilloscope_paint/paint_mode.h), compiled by the extension's block: not loaded
# from here, so that the mode alone is refused rather than compiling the extension.
registry.register_mode_platform(platform_name(__name__), "paint", "zilloscope::zilloscope_mode_paint_register",
                                extensions={"paint": registry.REQUIRED})

CONFIG_SCHEMA = MODE_SCHEMA


async def to_code(config):
    await add_mode(config)
