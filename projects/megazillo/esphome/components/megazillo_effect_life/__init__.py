"""life: Conway's Game of Life, a new board every 22 s. For 192 x 64.

style: colonies (five colours that meet and take land from each other, the default), mandala (a kaleidoscope: seeds
with two mirrors) or machines (glider guns, ZILLO dissolving, spaceships and pulsars, in turn).
speed: pace of the whole scene, 1 = as designed; at most 2, as its steps cost each time (twice as many per frame at
2)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "life", "megazillo::register_life", sizes=registry.exactly(192, 64), icon="mdi:bacteria",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("colonies", "mandala", "machines", lower=True),
        cv.Optional("speed"): cv.float_range(0.25, 2),
    }))
