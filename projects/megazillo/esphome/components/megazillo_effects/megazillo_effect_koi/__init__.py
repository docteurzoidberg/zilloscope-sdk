"""koi: a pond seen from above, carps of seven coats over the pebbles, who come together when they are fed. For
192 x 64.

style: cycling (a whole day in 86 s, from the mist of the dawn to the night under the lanterns, the default), day or
night (always that hour, a round every 43 s).
season: tour (the four in turn, one a round or a day, the default) or the one to stay in.
rain: the shower of the summer, on by default.
hud: the name of the season as it begins, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "koi", "megazillo::register_koi", sizes=registry.exactly(192, 64), icon="mdi:spa",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("cycling", "day", "night", lower=True),
        cv.Optional("season"): registry.tour("spring", "summer", "autumn", "winter"),
        cv.Optional("rain"): cv.boolean,
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
