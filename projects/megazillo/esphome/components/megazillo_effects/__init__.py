"""Effects of Megazillo (192 x 64), registered in the zilloscope registry; they are moving, one by one, each to a
component of its own (megazillo_effect_<type>). Each effect here has its own files (<type>.cpp,
<type>.h) and registration function (megazillo::register_<type>): the device compiles only the effects its YAML names,
the simulator all of them (its test bench)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]

_SIZE = registry.exactly(192, 64)
_effect = registry.effects_of("megazillo", _SIZE, __name__)


FILTER_SOURCE_FILES = registry.source_filter(__name__)

# sweep: a bar of light sweeping across the display and back.
# speed: pace of the sweep, 1 = one way and back in 4 s.
_effect("sweep", cv.Schema({cv.Optional("speed"): registry.SPEED}))

CONFIG_SCHEMA = cv.Schema({})
