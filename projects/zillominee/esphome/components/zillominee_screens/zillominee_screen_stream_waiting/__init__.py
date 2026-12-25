"""zillominee_stream_waiting: the stream mode while no source sends pixels. A dim test card, a scan line passing down, E1.31
in a chip. For 35 x 25."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("zillominee_stream_waiting", "zillominee::register_stream_waiting_screen",
                         sizes=registry.exactly(35, 25), slots=("stream_waiting",))
