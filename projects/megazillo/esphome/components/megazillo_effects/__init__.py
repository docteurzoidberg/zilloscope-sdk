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
for _name in ("bubbles", "snow", "matrix", "trees", "aliens", "aurora", "warp", "sunset"):
    _effect(_name, cv.Schema({}))
# plasma: style megazillo (Megazillo's own, the default), lava (a lava lamp in a wide tank) or neon (the contour lines
# of a plasma field). speed: pace of the whole scene, 1 = as designed.
_effect("plasma", cv.Schema({
    cv.Optional("style"): cv.one_of("megazillo", "lava", "neon", lower=True),
    cv.Optional("speed"): cv.float_range(0.25, 4),
}))

# sweep: a bar of light sweeping across the display and back.
# speed: pace of the sweep, 1 = one way and back in 4 s.
_effect("sweep", cv.Schema({cv.Optional("speed"): cv.float_range(0.25, 4)}))

CONFIG_SCHEMA = cv.Schema({})
