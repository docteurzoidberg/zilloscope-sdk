"""midnight: the New Year, in three parts: a countdown, its grand finale, a celebration. For 35 x 25.

part: countdown (by default; at zero it goes on to the finale by itself, to be exact), finale (a volley, the year under
fireworks and confetti) or celebration (BONNE ANNÉE, a toast, the year).
countdown: seconds before midnight, 10 to 3600, 600 by default, for the part of that name: minutes and seconds, then
large digits for the last minute. It runs from its start, whatever the time: Home Assistant starts it that long before.
year: the year to show, four digits; by default, the one of the nearest New Year, from the display's clock."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "midnight", "zillominee::register_midnight", sizes=registry.exactly(35, 25), icon="mdi:party-popper",
    schema=cv.Schema({
        cv.Optional("part"): cv.one_of("countdown", "finale", "celebration", lower=True),
        cv.Optional("countdown"): cv.int_range(min=10, max=3600),
        cv.Optional("year"): cv.int_range(min=1000, max=9999),
    }))
