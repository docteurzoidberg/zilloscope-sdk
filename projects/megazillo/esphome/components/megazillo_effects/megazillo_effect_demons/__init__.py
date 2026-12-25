"""demons: a soldier alone against demons, seen through his eyes, who plays by himself, another map every 45 s, in four
places in turn: rooms of all heights, courtyards under the sky, pools, three weapons, a horned lord, then the gate.
For 192 x 64.

place: tour (the four in turn, the default) or the one to stay in.
hud: the bar under the view (shells, life, his face, armour, demons killed), on by default; false gives the whole
height to the view, with the weapon alone. The name of the place and the score at the end stay.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "demons", "megazillo::register_demons", sizes=registry.exactly(192, 64), icon="mdi:emoticon-devil",
    schema=cv.Schema({
        cv.Optional("place"): registry.tour("base", "citadel", "foundry", "inferno"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
