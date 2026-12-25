"""storm: a storm by night, a round every 40 s: rain, neon signs, lightning that lights up the clouds. For 192 x 64.

place: tour (the three in turn, the default), window (the city out of focus behind the glass, drops that hold it
sharp and upside down), street (signs, umbrellas and cars, all of it again on the wet road) or sea (a lighthouse, a
boat in the waves).
cat: the cat of the window and its mug, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "storm", "megazillo::register_storm", sizes=registry.exactly(192, 64), icon="mdi:weather-lightning-rainy",
    schema=cv.Schema({
        cv.Optional("place"): registry.tour("window", "street", "sea"),
        cv.Optional("cat"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
