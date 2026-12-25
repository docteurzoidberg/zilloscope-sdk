"""plasma: colours that flow into each other. For 35 x 25.

style: megazillo (Megazillo's own, the default), rainbow (the classic plasma, softer), lava (a lava lamp) or neon
(the contour lines of the plasma).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "plasma", "zillominee::register_plasma", sizes=registry.exactly(35, 25), icon="mdi:blur",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("megazillo", "rainbow", "lava", "neon", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
