"""artillery: two teams of three moles who shoot at each other by themselves on an island that the blasts dig, a battle
every 55 s. For 192 x 64.

close_up: twice as large, the picture goes with the mole and its shot (off by default: the whole island).
place: tour (meadow, canyon, snow, moon in turn, the default) or the one to stay in; the moon pulls less.
hud: the points and the wind, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "artillery", "megazillo::register_artillery", sizes=registry.exactly(192, 64), icon="mdi:bullseye-arrow",
    schema=cv.Schema({
        cv.Optional("close_up"): cv.boolean,
        cv.Optional("place"): registry.tour("meadow", "canyon", "snow", "moon"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
