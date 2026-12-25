"""megazillo_stream_remote: a stream seen from a mirror that cannot get its frames (the relay brings them to the cards). A
title, a line of text and a scan line passing down. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("megazillo_stream_remote", "megazillo::register_stream_remote_screen",
                         sizes=registry.exactly(192, 64), slots=("stream_remote",))
