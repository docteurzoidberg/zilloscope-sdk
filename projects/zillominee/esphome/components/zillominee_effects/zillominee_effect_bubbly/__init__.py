"""bubbly: the display is a glass of champagne: it fills, foams, settles and sparkles, then empties. For 35 x 25.

speed: pace of the whole scene, 1 = a glass every 40 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("bubbly", "zillominee::register_bubbly", sizes=registry.exactly(35, 25), icon="mdi:glass-flute",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
