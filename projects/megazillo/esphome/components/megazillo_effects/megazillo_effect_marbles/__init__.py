"""marbles: glass marbles that roll with the display's tilt and jump at a tap on the frame (the motion capability,
required: without it, the unavailable screen). For 192 x 64.

count: how many, 34 by default."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "marbles", "megazillo::register_marbles", sizes=registry.exactly(192, 64), icon="mdi:billiards",
    schema=cv.Schema({cv.Optional("count"): cv.int_range(4, 80)}),
    extensions={"motion": registry.REQUIRED})
