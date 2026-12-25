"""snow: a moonlit winter village under twinkling stars, three depths of snowflakes pushed by a slow wind, and Santa's
sleigh crossing the sky about every 26 s. For 192 x 64.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("snow", "megazillo::register_snow", sizes=registry.exactly(192, 64), icon="mdi:snowflake",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
