"""bricks: a brick breaker that plays by itself, a new wall every 45 s. For 192 x 64.

style: classic (a paddle at the bottom, the default), duel (two paddles at the sides, the wall between them) or
pictures (the wall is a picture in small bricks).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "bricks", "megazillo::register_bricks", sizes=registry.exactly(192, 64), icon="mdi:wall",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("classic", "duel", "pictures", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
