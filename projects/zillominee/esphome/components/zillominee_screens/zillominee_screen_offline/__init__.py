"""zillominee_offline: mirrors only, when the display publishes nothing. For 35 x 25.

style: mast (a radio mast searching for a signal, the default), unplugged (a plug out of its socket) or no_signal (grey
television snow).
scroller: the colour line along the bottom edge, unlit, with a slow sweep (true by default)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen(
    "zillominee_offline", "zillominee::register_offline_screen", sizes=registry.exactly(35, 25), slots=("offline",),
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("mast", "unplugged", "no_signal", lower=True),
        cv.Optional("scroller"): cv.boolean,
    }))
