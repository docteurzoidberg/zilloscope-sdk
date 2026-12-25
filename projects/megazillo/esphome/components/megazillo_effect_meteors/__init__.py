"""meteors: a ship in a field of rocks, that plays by itself, a new wave every 45 s. For 192 x 64.

style: arcade (bare lines of light, the default), neon (coloured tubes over a grid that every blast bends), relief
(rocks in relief, a planet behind) or deep (the same, the screen following the ship through a larger world, with a
radar).
ships: 1 (the default) or 2, each with its score.
hud: the scores and the ships left, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "meteors", "megazillo::register_meteors", sizes=registry.exactly(192, 64), icon="mdi:rocket-launch",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("arcade", "neon", "relief", "deep", lower=True),
        cv.Optional("ships"): cv.int_range(1, 2),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
