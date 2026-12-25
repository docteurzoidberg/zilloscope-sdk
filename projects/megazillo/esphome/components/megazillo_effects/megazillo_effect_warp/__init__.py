"""warp: stars rushing past, and a jump through hyperspace every 14 s. hud, tunnel and colors combine freely. For
192 x 64.

hud: the marks of the ship and the warp factor, on by default.
tunnel: rings rushing past during the jump.
colors: rainbow streaks during the jump.
ludicrous: another jump, through light speed, ridiculous speed and ludicrous speed until the stars weave a tartan,
then the brakes: tour (another tartan at each jump) or the one to keep; without it, the usual jump. Its tunnel and
its colours are the tartan's: neither tunnel: true nor colors: true with it. hud is then the names of the speeds, the
warp factor and its gauge.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})


def _ludicrous_alone(options):
    others = [other for other in ("tunnel", "colors") if options.get(other)]
    if "ludicrous" in options and others:
        raise cv.Invalid(f"warp: {' and '.join(others)} cannot go with ludicrous, whose jump has a tunnel and colours "
                         f"of its own (the tartan's): remove {'them' if len(others) > 1 else 'it'}, or remove ludicrous")
    return options


registry.register_effect(
    "warp", "megazillo::register_warp", sizes=registry.exactly(192, 64), icon="mdi:rocket-launch",
    schema=cv.Schema({
        cv.Optional("hud"): cv.boolean,
        cv.Optional("tunnel"): cv.boolean,
        cv.Optional("colors"): cv.boolean,
        cv.Optional("ludicrous"): registry.tour("red", "green", "blue", "gold"),
        cv.Optional("speed"): registry.SPEED,
    }).add_extra(_ludicrous_alone))
