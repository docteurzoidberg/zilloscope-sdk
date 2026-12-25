"""sunset: a striped sun behind mountains under a violet and orange sky, a grid rolling towards the viewer. The options
combine freely. For 192 x 64.

cycle: the sun sets and rises again over 90 s.
background: mountains (the default) or city (its windows change every 4 s).
foreground: grid (the default) or sea (the sun's reflection).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "sunset", "megazillo::register_sunset", sizes=registry.exactly(192, 64), icon="mdi:weather-sunset",
    schema=cv.Schema({
        cv.Optional("cycle"): cv.boolean,
        cv.Optional("background"): cv.one_of("mountains", "city", lower=True),
        cv.Optional("foreground"): cv.one_of("grid", "sea", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
