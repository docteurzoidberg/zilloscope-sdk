"""dungeon: four adventurers in a dungeon, seen through their eyes, who play by themselves, another level every 45 s, in
four places in turn: corridors with torches, gold, a door that goes up, a chest, two monsters to fight blow by blow,
then the stairs. For 192 x 64.

place: tour (the four in turn, the default) or the one to stay in.
hud: the four faces and their life, the map that fills in, the line of text, on by default; false leaves the view,
with the name of the place and what flies in a fight.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "dungeon", "megazillo::register_dungeon", sizes=registry.exactly(192, 64), icon="mdi:treasure-chest",
    schema=cv.Schema({
        cv.Optional("place"): registry.tour("crypt", "sewers", "temple", "forge"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
