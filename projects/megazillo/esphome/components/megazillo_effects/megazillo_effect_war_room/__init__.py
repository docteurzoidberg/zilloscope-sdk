"""war_room: the end of the world. For 192 x 64.

style: phosphor (a green phosphor screen, the default: DEFCON 5 to 1, missiles over the map of the world, a mushroom
cloud, GAME OVER; a round every 42 s), cinema (a red alert and its countdown, the launch of a missile, its fall on a
city; 43.5 s) or archive (the same launch and city on an old brown reel, after its leader; 34.5 s).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "war_room", "megazillo::register_war_room", sizes=registry.exactly(192, 64), icon="mdi:nuke",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("phosphor", "cinema", "archive", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
