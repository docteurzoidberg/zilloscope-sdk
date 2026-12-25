"""plasma: colours that flow into each other. For 192 x 64.

style: megazillo (Megazillo's own, the default), lava (a lava lamp in a wide tank) or neon (the contour lines of a
plasma field).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "plasma", "megazillo::register_plasma", sizes=registry.exactly(192, 64), icon="mdi:blur",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("megazillo", "lava", "neon", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
