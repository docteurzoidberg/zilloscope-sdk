"""zillominee_ota: an update over the network. OTA, a bar that fills with a shine along it, its percentage; then OK in green
or ERR in red. For 35 x 25."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("zillominee_ota", "zillominee::register_ota_screen", sizes=registry.exactly(35, 25),
                         slots=("ota",))
