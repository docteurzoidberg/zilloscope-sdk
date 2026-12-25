"""zillominee_clock: the clock mode's view. For 35 x 25.

style: digital (hours and minutes, a bar of the seconds, the date; the default) or analog (a dial, the digits beside it).
hour_color, min_color: the hours and the minutes, or their hands (amber and white by default).
date_color: the date, digital only (khaki by default).
second_color: the bar of the seconds, or their dot (red by default).
scroller: the colour line along the bottom edge (true by default)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_view(
    "clock", "zillominee_clock", "zillominee::register_clock_view", sizes=registry.exactly(35, 25),
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("digital", "analog", lower=True),
        cv.Optional("hour_color"): registry.color,
        cv.Optional("min_color"): registry.color,
        cv.Optional("date_color"): registry.color,
        cv.Optional("second_color"): registry.color,
        cv.Optional("scroller"): cv.boolean,
    }))
