"""aliens: a stroll on a planet, its inhabitants and the saucer that comes over them. For 35 x 25.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("aliens", "zillominee::register_aliens", sizes=registry.exactly(35, 25), icon="mdi:alien",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
