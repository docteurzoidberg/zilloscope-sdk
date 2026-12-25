"""megazillo_waiting: the screen after the splash, while the Wi-Fi, Home Assistant or the time are not there. A radar on
the left, a terminal with the status on the right, a small alien on patrol below. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("megazillo_waiting", "megazillo::register_waiting_screen", sizes=registry.exactly(192, 64),
                         slots=("waiting",))
