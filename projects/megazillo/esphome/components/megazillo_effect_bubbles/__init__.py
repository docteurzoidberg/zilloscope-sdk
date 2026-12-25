"""bubbles: under water: light rays from the surface, seaweed on a sandy floor, bubbles of five sizes that rise from
three vents and pop at the surface. For 192 x 64.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "bubbles", "megazillo::register_bubbles", sizes=registry.exactly(192, 64), icon="mdi:chart-bubble",
    schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
