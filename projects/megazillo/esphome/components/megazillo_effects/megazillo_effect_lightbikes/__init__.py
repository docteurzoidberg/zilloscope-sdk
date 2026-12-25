"""lightbikes: four riders on machines of light who play by themselves, a round every 25 s; each leaves a wall, and the
last one to ride wins. For 192 x 64.

style: above (the whole arena from above, the default), arena (in perspective, from the stands) or behind (the camera
rides behind one of the four, takes another when they lose, and goes round the winner).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "lightbikes", "megazillo::register_lightbikes", sizes=registry.exactly(192, 64), icon="mdi:motorbike-electric",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("above", "arena", "behind", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
