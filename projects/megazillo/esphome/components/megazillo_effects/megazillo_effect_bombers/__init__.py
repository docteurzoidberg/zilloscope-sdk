"""bombers: four players who lay bombs in a maze, a round every 49 s that ends with one winner, four arenas in turn (a
garden, ice, a factory, a beach). For 192 x 64.

style: classic (the default) or dark (the same rounds in a dark maze, lit by the players' lamps, the fuses and the
flames).
arena: tour (the four in turn, the default) or the one to stay in.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "bombers", "megazillo::register_bombers", sizes=registry.exactly(192, 64), icon="mdi:bomb",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("classic", "dark", lower=True),
        cv.Optional("arena"): registry.tour("garden", "ice", "factory", "beach"),
        cv.Optional("speed"): registry.SPEED,
    }))
