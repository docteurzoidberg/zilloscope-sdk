"""aurora: northern lights: a green curtain fading into violet, a fainter magenta one above, mountains and pines, all
mirrored in a rippling lake. For 192 x 64.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "aurora", "megazillo::register_aurora", sizes=registry.exactly(192, 64), icon="mdi:weather-night",
    schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
