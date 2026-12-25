"""muncher: a hungry hero who eats every crumb of a maze, hunted by four pursuers; four large crumbs turn the hunt round
for a while. It plays by itself, a level every 55 s. For 192 x 64.

style: modern (hedges, coral, stone, tubes of light, the default) or retro (thin lines on black, flat colours; the
same levels).
world: tour (garden, reef, manor, factory in turn, the default) or the one to stay in.
hud: the lives and the gauge of the crumbs, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "muncher", "megazillo::register_muncher", sizes=registry.exactly(192, 64), icon="mdi:cookie",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("modern", "retro", lower=True),
        cv.Optional("world"): registry.tour("garden", "reef", "manor", "factory"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
