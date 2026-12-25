"""fire: the fire of the original Zillominee, black, red, yellow then white. For 35 x 25.

speed: the pace of the flames, 10 by default, the original's.

The algorithm is Liemmerle's, as the original firmware credited it."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("fire", "zillominee::register_fire", sizes=registry.exactly(35, 25), icon="mdi:fire",
                         schema=cv.Schema({cv.Optional("speed"): cv.int_range(1, 100)}))
