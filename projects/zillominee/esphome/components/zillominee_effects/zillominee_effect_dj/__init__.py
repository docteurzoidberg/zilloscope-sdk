"""dj: a DJ behind the decks, a wall of equaliser behind, the crowd in front. The beat is made up, no microphone is used.
For 35 x 25.

speed: pace of the whole scene, 1 = 121 beats a minute."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("dj", "zillominee::register_dj", sizes=registry.exactly(35, 25), icon="mdi:turntable",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
