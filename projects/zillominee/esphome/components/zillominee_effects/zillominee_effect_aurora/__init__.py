"""aurora: two curtains of northern lights over a line of pines. For 35 x 25.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "aurora", "zillominee::register_aurora", sizes=registry.exactly(35, 25), icon="mdi:weather-night",
    schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
