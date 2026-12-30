"""jukebox: an old jukebox, its neon arches, the bubbles in its tubes, a record that turns, notes that fly away.
For 35 x 25.

speed: pace of the whole scene, 1 = 121 beats a minute."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("jukebox", "zillominee::register_jukebox", sizes=registry.exactly(35, 25), icon="mdi:music-box",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
