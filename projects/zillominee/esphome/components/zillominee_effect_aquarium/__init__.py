"""aquarium: a glide from a lit reef down to the abyss and back, in a world four screens wide. For 35 x 25.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "aquarium", "zillominee::register_aquarium", sizes=registry.exactly(35, 25), icon="mdi:fishbowl-outline",
    schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
