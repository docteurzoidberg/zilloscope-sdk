"""train: trains seen from outside, each in a land of its own; the camera slides along the cars and comes back. For
192 x 64.

style: tour (each train in turn, 40 s each, the default), steam, bullet, freight, night, frontier or metro.
landscape: own (the train's, the default), country, bay, plains, north, desert or city.
light: cycle (a day in 4 minutes, the default), morning, day, evening or night; the city's is always the night's.
weather: petals, snow, rain and storms, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "train", "megazillo::register_train", sizes=registry.exactly(192, 64), icon="mdi:train",
    schema=cv.Schema({
        cv.Optional("style"): registry.tour("steam", "bullet", "freight", "night", "frontier", "metro"),
        cv.Optional("landscape"): cv.one_of("own", "country", "bay", "plains", "north", "desert", "city", lower=True),
        cv.Optional("light"): cv.one_of("cycle", "morning", "day", "evening", "night", lower=True),
        cv.Optional("weather"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
