"""megazillo_offline: mirrors only, when the display publishes nothing. A radio mast searching for a signal, OFFLINE, the
time it was last seen. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("megazillo_offline", "megazillo::register_offline_screen", sizes=registry.exactly(192, 64),
                         slots=("offline",))
