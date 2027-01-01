"""fighters: a fighting game of its own that plays by itself, match after match: six original characters (Squall, a storm
sailor; Kiln, a glass smith; Brine, a deep-sea diver; Thistle, an old gardener; Volta, who keeps the trams running; Moth, a
dancer of the night), with chains of blows, guards, throws and a special move each, in six places in turn. The first to win
two rounds takes the match, 66 s. For 192 x 64. The pictures are baked by art/generate.mjs, in the pack fighters.zsp.

place: where they fight, in_turn (another place each match) or one of the six.
left, right: who fights on that side; any: drawn, never the same on both sides.
bars: the health bars, the names and the rounds won.
combos: the counter of the blows that follow each other."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

_FIGHTERS = ("any", "squall", "kiln", "brine", "thistle", "volta", "moth")
_PLACES = ("in_turn", "harbour", "glassworks", "market", "greenhouse", "observatory", "aquarium")


def _two_fighters(config):
    if config.get("left", "any") != "any" and config.get("left") == config.get("right"):
        raise cv.Invalid(f"left and right: two different fighters, not {config['left']} twice")
    return config


registry.register_effect("fighters", "megazillo::register_fighters", sizes=registry.exactly(192, 64),
                         icon="mdi:boxing-glove", assets="fighters.zsp", schema=cv.Schema({
                             cv.Optional("place"): cv.one_of(*_PLACES, lower=True),
                             cv.Optional("left"): cv.one_of(*_FIGHTERS, lower=True),
                             cv.Optional("right"): cv.one_of(*_FIGHTERS, lower=True),
                             cv.Optional("bars"): cv.boolean,
                             cv.Optional("combos"): cv.boolean,
                         }).add_extra(_two_fighters))
