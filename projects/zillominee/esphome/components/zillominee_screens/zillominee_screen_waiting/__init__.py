"""zillominee_waiting: the screen after the splash, while the Wi-Fi or Home Assistant is not ready. A small radar, the
signal and a light (red: starting, amber: waiting for the time), a small alien on patrol, the colour line. For 35 x 25."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("zillominee_waiting", "zillominee::register_waiting_screen",
                         sizes=registry.exactly(35, 25), slots=("waiting",))
