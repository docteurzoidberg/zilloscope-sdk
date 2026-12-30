"""conga: a conga line of party people in pointed hats, hands on the shoulders of the one in front, a dog at the end.
For 35 x 25.

speed: pace of the whole scene, 1 = a pass every 11 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("conga", "zillominee::register_conga", sizes=registry.exactly(35, 25), icon="mdi:human-queue",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
