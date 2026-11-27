"""Effects of the Zillominee (35 x 25), ported from its original firmware and registered in the zilloscope registry
(PLAN-ZILLOMINEE.md, step Z3): fire, aquarium (in place of the bubbles), sapin, snow, aliens and aurora
for now; matrix, plasma and warp follow."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]

_REGISTER = "zillominee::zillominee_effects_register"
_SIZE = registry.exactly(35, 25)

registry.register_effect("fire", _REGISTER, sizes=_SIZE, schema=cv.Schema({cv.Optional("speed"): cv.int_range(1, 100)}))
# speed: pace of the whole scene, 1 = the mock-up (camera at 2 px/s, a lap of the world in 75 s).
registry.register_effect("aquarium", _REGISTER, sizes=_SIZE, schema=cv.Schema({cv.Optional("speed"): cv.float_range(0.25, 4)}))
# speed: pace of the whole scene, 1 = the mock-up.
registry.register_effect("sapin", _REGISTER, sizes=_SIZE, schema=cv.Schema({cv.Optional("speed"): cv.float_range(0.25, 4)}))
registry.register_effect("snow", _REGISTER, sizes=_SIZE, schema=cv.Schema({cv.Optional("speed"): cv.float_range(0.25, 4)}))
registry.register_effect("aliens", _REGISTER, sizes=_SIZE, schema=cv.Schema({cv.Optional("speed"): cv.float_range(0.25, 4)}))
registry.register_effect("aurora", _REGISTER, sizes=_SIZE, schema=cv.Schema({cv.Optional("speed"): cv.float_range(0.25, 4)}))

CONFIG_SCHEMA = cv.Schema({})
