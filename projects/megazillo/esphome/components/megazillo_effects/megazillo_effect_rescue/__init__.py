"""rescue: twenty gnomes who go home through a cave on three floors, by themselves, a level every 57 s: they walk
straight on and turn back at walls; the first who gets where the way is cut builds a bridge, digs a tunnel, a shaft
or a ramp, or lays a bomb, and another holds the others back. Everybody gets home. For 192 x 64.

place: tour (mine, garden, ice, works in turn, the default) or the one to stay in.
hud: how many are home, and brackets around who works or is ahead, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "rescue", "megazillo::register_rescue", sizes=registry.exactly(192, 64), icon="mdi:pickaxe",
    schema=cv.Schema({
        cv.Optional("place"): registry.tour("mine", "garden", "ice", "works"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
