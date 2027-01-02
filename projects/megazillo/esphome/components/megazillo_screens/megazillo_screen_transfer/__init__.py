"""megazillo_transfer: a file received on the memory card. The card filling up, the file's name, a bar and its
percentage, then READY or FAILED. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("megazillo_transfer", "megazillo::register_transfer_screen", sizes=registry.exactly(192, 64),
                         slots=("transfer",))
