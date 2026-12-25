"""megazillo_clock: the clock mode's view. Hours and minutes in amber, a bar of the seconds, the date, the colour line.
For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_view("clock", "megazillo_clock", "megazillo::register_clock_view", sizes=registry.exactly(192, 64))
