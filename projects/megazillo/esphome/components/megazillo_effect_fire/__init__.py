"""fire: heat that spreads upwards in whole numbers, with wind and sparks. For 192 x 64.

block: the size of a cell of the fire in pixels, 2 by default (1 fine, 4 coarse).
speed: pace of the whole scene, 1 = as designed; at most 2, as its steps cost each time (twice as many per frame at
2)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "fire", "megazillo::register_fire", sizes=registry.exactly(192, 64), icon="mdi:fire",
    schema=cv.Schema({
        cv.Optional("block"): cv.one_of(1, 2, 4, int=True),
        cv.Optional("speed"): cv.float_range(0.25, 2),
    }))
