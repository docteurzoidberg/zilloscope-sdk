"""plumber: a platform game that plays by itself, a new level every 48 s, four worlds in turn (day, cave, forest,
castle). For 192 x 64.

world: tour (the four in turn, the default) or the one to stay in.
hud: the coins and the time, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "plumber", "megazillo::register_plumber", sizes=registry.exactly(192, 64), icon="mdi:gamepad-variant",
    schema=cv.Schema({
        cv.Optional("world"): registry.tour("day", "cave", "forest", "castle"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
