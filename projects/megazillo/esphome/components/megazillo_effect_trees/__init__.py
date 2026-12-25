"""trees: five Christmas trees on fresh snow under a night sky: tinsel, bulbs in the seven legacy colours that twinkle,
chase and wave, a star on the big one, presents. For 192 x 64.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("trees", "megazillo::register_trees", sizes=registry.exactly(192, 64), icon="mdi:pine-tree",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
