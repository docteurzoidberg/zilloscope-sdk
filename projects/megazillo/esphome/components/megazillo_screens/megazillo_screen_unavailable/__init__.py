"""megazillo_unavailable: an effect that cannot run. What it lacks: a sensor ("NO MOTION"), or its pack of assets on the
memory card, and then the name of the file. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("megazillo_unavailable", "megazillo::register_unavailable_screen",
                         sizes=registry.exactly(192, 64), slots=("unavailable",))
