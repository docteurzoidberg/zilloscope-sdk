"""marble_run: a machine that marbles go through, one every 1.3 s: a lift, a loop, a see-saw, then a zigzag and bars
that ring, or a jump and a big wheel or a bowl. For 192 x 64.

style: workshop (the whole machine, in wood and steel, the default) or close_up (twice as large, a toy in the open
air: the display follows a marble, then another).
neon: lines of light in the dark, a trail behind each marble, in both styles; off by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "marble_run", "megazillo::register_marble_run", sizes=registry.exactly(192, 64), icon="mdi:ferris-wheel",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("workshop", "close_up", lower=True),
        cv.Optional("neon"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
