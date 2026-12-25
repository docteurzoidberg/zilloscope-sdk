"""warp: stars rushing towards the viewer, and a hyperspace jump every 14 s. For 35 x 25.

hud: the brackets around the centre and the warp factor, on by default.
tunnel: rings that rush past during the jump, off by default.
colors: each streak in the colour of its direction during the jump, off by default.
speed: pace of the whole scene, 1 = as designed.

The three combine freely."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "warp", "zillominee::register_warp", sizes=registry.exactly(35, 25), icon="mdi:rocket-launch",
    schema=cv.Schema({
        cv.Optional("hud"): cv.boolean,
        cv.Optional("tunnel"): cv.boolean,
        cv.Optional("colors"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
