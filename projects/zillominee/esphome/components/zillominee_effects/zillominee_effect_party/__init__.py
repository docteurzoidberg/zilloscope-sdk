"""party: balloons that rise and burst, curled streamers, two party people who blow their blowers at each other.
For 35 x 25.

speed: pace of the whole scene, 1 = a round of the blowers every 4 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("party", "zillominee::register_party", sizes=registry.exactly(35, 25), icon="mdi:balloon",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
