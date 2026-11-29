"""Effects of Megazillo (192 x 64), ported from its own firmware, registered in
the zilloscope registry. Each effect has its own files (<type>.cpp,
<type>.h) and registration function (megazillo::register_<type>): the device compiles only the effects its YAML names,
the simulator all of them (its test bench)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]

_SIZE = registry.exactly(192, 64)


def _effect(name, schema):
    registry.register_effect(name, f"megazillo::register_{name}", sizes=_SIZE, schema=schema,
                             sources=(f"{name}.cpp", f"{name}.h"), component=__name__)


FILTER_SOURCE_FILES = registry.source_filter(__name__)

# fire: Liemmerle's fire effect algorithm (fire.h).
# block: the fire's cell size in pixels, 2 by default (1 fine, 4 coarse).
_effect("fire", cv.Schema({cv.Optional("block"): cv.one_of(1, 2, 4, int=True)}))
for _name in ("bubbles", "snow", "matrix", "trees", "aliens", "aurora", "warp", "sunset", "plasma"):
    _effect(_name, cv.Schema({}))

CONFIG_SCHEMA = cv.Schema({})
