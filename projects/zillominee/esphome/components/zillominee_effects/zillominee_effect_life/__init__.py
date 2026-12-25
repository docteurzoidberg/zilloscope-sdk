"""life: Conway's Game of Life, a new board every 15 s. For 35 x 25.

style: colonies (three colours that take land from each other, the default), mandala (a rosette) or machines (the
famous patterns, four scenes in turn).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "life", "zillominee::register_life", sizes=registry.exactly(35, 25), icon="mdi:bacteria",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("colonies", "mandala", "machines", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
