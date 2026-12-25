"""megazillo_stream_waiting: the stream mode while no source sends pixels. A title, a line of text and a scan line passing
down. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("megazillo_stream_waiting", "megazillo::register_stream_waiting_screen",
                         sizes=registry.exactly(192, 64), slots=("stream_waiting",))
