"""fireworks: fireworks over a town and the river that mirrors them, another show every 45 s: shells one by one, in
pairs, over fountains, a volley, golden willows. The two options combine freely. For 192 x 64.

new_year: a countdown and wishes made of sparks open each show, the clock of the tower reaches midnight; off by
default.
close_up: no town, shells almost twice as large; off by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "fireworks", "megazillo::register_fireworks", sizes=registry.exactly(192, 64), icon="mdi:firework",
    schema=cv.Schema({
        cv.Optional("new_year"): cv.boolean,
        cv.Optional("close_up"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
