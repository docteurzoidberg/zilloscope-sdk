"""matrix: a rain of glyphs, white heads and green fading trails, each column at its own speed. For 192 x 64.

style: megazillo (this rain, the default) or origin (the Zillominee's original effect, scaled to 64 rows).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "matrix", "megazillo::register_matrix", sizes=registry.exactly(192, 64), icon="mdi:matrix",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("megazillo", "origin", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
