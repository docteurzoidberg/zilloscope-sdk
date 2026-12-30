"""dancefloor: three dancers on a floor lit on the beat, under a mirror ball and its beams. For 35 x 25.

speed: pace of the whole scene, 1 = 121 beats a minute."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("dancefloor", "zillominee::register_dancefloor", sizes=registry.exactly(35, 25),
                         icon="mdi:dance-ballroom", schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
