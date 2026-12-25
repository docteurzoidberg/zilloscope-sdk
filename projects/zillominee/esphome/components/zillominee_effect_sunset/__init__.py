"""sunset: a striped sun over a synthwave horizon. For 35 x 25.

cycle: the sun sets and rises again over 90 s, off by default.
background: mountains (the default) or city.
foreground: grid (the default) or sea.
speed: pace of the whole scene, 1 = as designed.

The three combine freely."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "sunset", "zillominee::register_sunset", sizes=registry.exactly(35, 25), icon="mdi:weather-sunset",
    schema=cv.Schema({
        cv.Optional("cycle"): cv.boolean,
        cv.Optional("background"): cv.one_of("mountains", "city", lower=True),
        cv.Optional("foreground"): cv.one_of("grid", "sea", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
