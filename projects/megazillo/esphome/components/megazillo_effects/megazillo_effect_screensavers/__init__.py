"""screensavers: the screen savers of the nineties, a chapter each. For 192 x 64.

style: tour (in turn, the default) or the one to stay in.
pipes, flying, lines, logo, maze, skyline: false leaves that one out of the tour (not all of them).
shuffle: a new order each round (the default), or the order above.
duration: the seconds of a chapter, 45 by default.
tube: the picture of an old tube shuts and opens again between two chapters (on by default), or a plain cut.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

_SAVERS = ("pipes", "flying", "lines", "logo", "maze", "skyline")


def _a_saver_left(options):
    if options.get("style", "tour") == "tour" and not any(options.get(saver, True) for saver in _SAVERS):
        raise cv.Invalid(f"screensavers: every saver is left out of the tour ({', '.join(_SAVERS)}): keep one of them")
    return options


registry.register_effect(
    "screensavers", "megazillo::register_screensavers", sizes=registry.exactly(192, 64), icon="mdi:television-classic",
    schema=cv.Schema({
        cv.Optional("style"): registry.tour(*_SAVERS),
        **{cv.Optional(saver): cv.boolean for saver in _SAVERS},
        cv.Optional("shuffle"): cv.boolean,
        cv.Optional("duration"): cv.int_range(20, 55),
        cv.Optional("tube"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }).add_extra(_a_saver_left))
