"""matrix: the digital rain. For 35 x 25.

style: rain (a character per LED, the default), glyphs (characters of 3 x 4 LEDs) or origin (the original firmware's
effect).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "matrix", "zillominee::register_matrix", sizes=registry.exactly(35, 25), icon="mdi:matrix",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("rain", "glyphs", "origin", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
