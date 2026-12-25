"""crystals: six-armed snow crystals spinning as they fall. For 192 x 64.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "crystals", "megazillo::register_crystals", sizes=registry.exactly(192, 64), icon="mdi:snowflake-variant",
    schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
