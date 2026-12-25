"""sweep: a bar of light sweeping across the display and back, its colour slowly turning. The example of the developer
guide. For 192 x 64.

speed: pace of the sweep, 1 = one way and back in 4 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "sweep", "megazillo::register_sweep", sizes=registry.exactly(192, 64), icon="mdi:arrow-left-right",
    schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
