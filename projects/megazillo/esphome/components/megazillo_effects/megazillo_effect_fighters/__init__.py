"""fighters: a fighting game of its own that plays by itself, match after match: two original characters (Squall, a storm
sailor, and Kiln, a glass smith) on a quay at sunset, with chains of blows, guards, throws and a special move each. For
192 x 64. The pictures are baked by art/generate.mjs.

bars: the health bars and the names.
combos: the counter of the blows that follow each other."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("fighters", "megazillo::register_fighters", sizes=registry.exactly(192, 64),
                         icon="mdi:boxing-glove", schema=cv.Schema({
                             cv.Optional("bars"): cv.boolean,
                             cv.Optional("combos"): cv.boolean,
                         }))
