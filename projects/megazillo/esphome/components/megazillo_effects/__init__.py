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

CONFIG_SCHEMA = cv.Schema({})
