"""gold_runner: a runner who takes all the gold of a level by himself: ladders, bars, bricks to dig, guards who fall in
the holes, then a ladder leads out. For 192 x 64.

style: modern (a painted world for each level, the default) or retro (flat colours on black, a line of score).
close_up: twice as large, the picture goes with the runner (off by default: the whole level).
world: tour (all in turn, the default) or the one to stay in.
hud: on by default; false removes the gold counter and the small name of the level, or the line of score of retro.
The large words of modern, at the start and at the end of a level, stay.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "gold_runner", "megazillo::register_gold_runner", sizes=registry.exactly(192, 64), icon="mdi:gold",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("modern", "retro", lower=True),
        cv.Optional("close_up"): cv.boolean,
        cv.Optional("world"): registry.tour("mine", "temple", "ice", "castle"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
