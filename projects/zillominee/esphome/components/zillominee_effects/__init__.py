"""Effects of the Zillominee (35 x 25), ported from its original firmware and registered in the zilloscope registry
(PLAN-ZILLOMINEE.md, step Z3): fire, aquarium (in place of the bubbles), sapin, snow, aliens, aurora,
matrix, plasma, warp and sunset."""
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
# style: rain (Megazillo's rain, one LED per character), glyphs (its 3 x 4 glyphs) or origin (the original effect).
registry.register_effect(
    "matrix",
    _REGISTER,
    sizes=_SIZE,
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("rain", "glyphs", "origin", lower=True),
        cv.Optional("speed"): cv.float_range(0.25, 4),
    }),
)

# style: megazillo (Megazillo's plasma, as it is), rainbow (the classic plasma, softer), lava (a lava lamp) or neon (the
# plasma's contour lines).
registry.register_effect(
    "plasma",
    _REGISTER,
    sizes=_SIZE,
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("megazillo", "rainbow", "lava", "neon", lower=True),
        cv.Optional("speed"): cv.float_range(0.25, 4),
    }),
)

# hud: Megazillo's HUD (on by default); tunnel: rings during the jump; colors: rainbow streaks during the jump. They
# combine freely.
registry.register_effect(
    "warp",
    _REGISTER,
    sizes=_SIZE,
    schema=cv.Schema({
        cv.Optional("hud"): cv.boolean,
        cv.Optional("tunnel"): cv.boolean,
        cv.Optional("colors"): cv.boolean,
        cv.Optional("speed"): cv.float_range(0.25, 4),
    }),
)

# cycle: the sun sets and rises over 90 s; background: mountains or city; foreground: grid or sea. They combine freely.
registry.register_effect(
    "sunset",
    _REGISTER,
    sizes=_SIZE,
    schema=cv.Schema({
        cv.Optional("cycle"): cv.boolean,
        cv.Optional("background"): cv.one_of("mountains", "city", lower=True),
        cv.Optional("foreground"): cv.one_of("grid", "sea", lower=True),
        cv.Optional("speed"): cv.float_range(0.25, 4),
    }),
)

CONFIG_SCHEMA = cv.Schema({})
