"""zillominee_stream_remote: a stream seen from a mirror that cannot get its frames (the relay brings them to the cards). An
antenna and its waves, LIVE, a red dot blinking, the colour line. For 35 x 25."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("zillominee_stream_remote", "zillominee::register_stream_remote_screen",
                         sizes=registry.exactly(35, 25), slots=("stream_remote",))
