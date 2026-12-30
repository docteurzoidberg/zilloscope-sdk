"""cork: a bottle of champagne that shakes harder and harder, then pops: the cork bounces off the edges, the foam rises.
For 35 x 25.

speed: pace of the whole scene, 1 = a bottle every 12 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("cork", "zillominee::register_cork", sizes=registry.exactly(35, 25), icon="mdi:bottle-wine",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
