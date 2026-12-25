"""aquarium: the Zillominee's panorama of a reef and an abyss, scrolling. The three options combine freely. For
192 x 64.

depth: a near plane in parallax, soft light shafts, tails beating.
inhabitants: a wreck, an anglerfish, garden eels, sponges, urchins.
life: a second clownfish, a silver shoal, a sea turtle.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "aquarium", "megazillo::register_aquarium", sizes=registry.exactly(192, 64), icon="mdi:fish",
    schema=cv.Schema({
        cv.Optional("depth"): cv.boolean,
        cv.Optional("inhabitants"): cv.boolean,
        cv.Optional("life"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
