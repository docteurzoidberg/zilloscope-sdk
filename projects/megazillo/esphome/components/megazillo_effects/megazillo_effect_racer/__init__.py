"""racer: a road race seen from behind, that plays by itself, a new stage every 45 s: bends, hills, traffic to overtake.
For 192 x 64.

vehicle: car (an open car, the default), motorbike (it leans in the bends) or formula (the grand prix: the lights,
seven cars to overtake, the finish).
style: tour (the four places in turn, with a tunnel between two of them, the default) or the one to stay in; no
effect with formula, which has a circuit of its own.
hud: the time or the position, the speed, the name of the stage, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "racer", "megazillo::register_racer", sizes=registry.exactly(192, 64), icon="mdi:car-convertible",
    schema=cv.Schema({
        cv.Optional("vehicle"): cv.one_of("car", "motorbike", "formula", lower=True),
        cv.Optional("style"): registry.tour("coast", "desert", "city", "alps"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
