"""snow: six-branched crystals that turn as they fall, in front of a fine snowfall. For 35 x 25.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("snow", "zillominee::register_snow", sizes=registry.exactly(35, 25), icon="mdi:snowflake",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
