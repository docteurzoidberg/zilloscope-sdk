"""ducks: cartoon ducks, by themselves. For 192 x 64.

style: pond (a mother and her ducklings, the default), bath (rubber ducks on the waves of a bathtub), dance (a troupe
under a mirror ball), squadron (in formation over the fields) or popart (large portraits that talk in turn).
ducks: how many of them, 2 to 9, 6 by default (the ducklings of the pond; at most 7 in the dance; 2 to 6 portraits).
costume: random (each its own, the default), none, or the one they all wear.
quack: what they say, quack (the default), coin (in French) or none.
gags: on by default, what happens to them every 10 to 13 s (the pond, the squadron), the large wave of the bath, the
wave of the dancers, the portraits that look away.
speed: pace of the whole scene, 1 = as designed.

Three options are not of every style, and are refused in the others:
plumage: mixed (the default) or the one of all of them; not popart, which has its inks.
time: cycling (a day in 96 s, the default) or an hour that stays; pond, squadron.
bubbles: 0 to 30, 14 by default; bath."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

_OPTIONS_OF = {"plumage": ("pond", "bath", "dance", "squadron"), "time": ("pond", "squadron"),
               "bubbles": ("bath",)}


def _options_of_its_style(options):
    style = options.get("style", "pond")
    for option, styles in _OPTIONS_OF.items():
        if option in options and style not in styles:
            raise cv.Invalid(f"ducks: the {style} style has no {option}, only {', '.join(styles)}: remove it")
    return options


registry.register_effect(
    "ducks", "megazillo::register_ducks", sizes=registry.exactly(192, 64), icon="mdi:feather",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("pond", "bath", "dance", "squadron", "popart", lower=True),
        cv.Optional("ducks"): cv.int_range(2, 9),
        cv.Optional("plumage"): cv.one_of("mixed", "yellow", "white", "mallard", "pink", "blue", lower=True),
        cv.Optional("costume"): cv.one_of("random", "none", "party", "crown", "top_hat", "pirate", "cap", "propeller",
                                          "viking", "santa", "bow", "shades", lower=True),
        cv.Optional("time"): cv.one_of("cycling", "day", "sunset", "night", lower=True),
        cv.Optional("quack"): cv.one_of("quack", "coin", "none", lower=True),
        cv.Optional("gags"): cv.boolean,
        cv.Optional("bubbles"): cv.int_range(0, 30),
        cv.Optional("speed"): registry.SPEED,
    }).add_extra(_options_of_its_style))
