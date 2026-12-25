"""sapin: a Christmas tree on the snow at night, its garland, its presents and Santa's sleigh in the sky. For 35 x 25.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("sapin", "zillominee::register_sapin", sizes=registry.exactly(35, 25), icon="mdi:pine-tree",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
