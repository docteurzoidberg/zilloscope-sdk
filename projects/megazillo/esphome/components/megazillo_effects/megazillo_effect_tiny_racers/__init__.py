"""tiny_racers: four tiny racers at home and around it, seen from above, who play by themselves, a race every 45 s:
cars, boats and planes. The picture follows the first one; whoever is left behind is out; three points win. For
192 x 64.

place: tour (all of them in turn, the default), breakfast, desk, workbench, billiards, bath, pond, bedroom or garden.
hud: the points of the four, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "tiny_racers", "megazillo::register_tiny_racers", sizes=registry.exactly(192, 64), icon="mdi:go-kart",
    schema=cv.Schema({
        cv.Optional("place"): registry.tour("breakfast", "desk", "workbench", "billiards", "bath",
                                            "pond", "bedroom", "garden"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
