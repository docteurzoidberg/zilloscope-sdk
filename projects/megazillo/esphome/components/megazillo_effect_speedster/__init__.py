"""speedster: a hare who runs very fast, another run every 45 s, in four zones in turn: hills, loops, springs, machines
to bounce on, rings to take, then the gate. For 192 x 64.

style: run (a large hare, the camera goes round the loops with it, the default), course (a small one, whole loops on
the display) or pipe (seen from behind in a pipe, rings to take and bombs to avoid).
zone: tour (the four in turn, the default) or the one to stay in.
hud: the rings and the time, on by default; false removes them, the title cards stay.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "speedster", "megazillo::register_speedster", sizes=registry.exactly(192, 64), icon="mdi:rabbit",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("run", "course", "pipe", lower=True),
        cv.Optional("zone"): registry.tour("meadow", "canyon", "neon", "glacier"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
