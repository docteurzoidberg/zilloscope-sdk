"""blocks: two animals who play falling blocks against each other by themselves, a game every 44 s: the lines that one
clears go to the other as grey lines from below. For 192 x 64.

blocks: the look of the blocks, random (another one each game, the default), gems, neon, candy or wood.
scene: the scenery, random (another one each game, the default) or one of the same four; the two are drawn apart.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

_BLOCKS = ("random", "gems", "neon", "candy", "wood")

registry.register_effect(
    "blocks", "megazillo::register_blocks", sizes=registry.exactly(192, 64), icon="mdi:toy-brick",
    schema=cv.Schema({
        cv.Optional("blocks"): cv.one_of(*_BLOCKS, lower=True),
        cv.Optional("scene"): cv.one_of(*_BLOCKS, lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
