"""mirror_ball: a large mirror ball that turns, its spots along the walls, coloured beams. For 35 x 25.

speed: pace of the whole scene, 1 = 121 beats a minute, a turn of the ball every 13 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("mirror_ball", "zillominee::register_mirror_ball", sizes=registry.exactly(35, 25),
                         icon="mdi:disco", schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
