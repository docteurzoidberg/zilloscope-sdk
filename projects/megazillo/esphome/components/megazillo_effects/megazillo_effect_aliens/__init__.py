"""aliens: creatures on a purple planet under a ringed giant: Blorbs that hop, Kriks that walk, Zibs that drift, and a
saucer with its beam about every 26 s. For 192 x 64.

speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("aliens", "megazillo::register_aliens", sizes=registry.exactly(192, 64), icon="mdi:alien",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
