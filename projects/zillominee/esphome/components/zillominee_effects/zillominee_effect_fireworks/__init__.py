"""fireworks: fireworks over a small town whose roofs their light reaches, with a finale every 24 s. For 35 x 25.

speed: pace of the whole scene, 1 = a finale every 24 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("fireworks", "zillominee::register_fireworks", sizes=registry.exactly(35, 25), icon="mdi:firework",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
