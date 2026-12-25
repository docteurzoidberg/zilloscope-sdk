"""shooter: a side-scrolling shooter that plays by itself, a raid every 48 s, four worlds in turn (a belt of rocks, a
hive, the clouds, a foundry), each with its boss. For 192 x 64.

style: console (shaded sprites in painted worlds, the default) or shadows (the same game as dark shapes against a
bright sky).
world: tour (the four in turn, the default) or the one to stay in.
hud: the score, the charge and the boss's strength, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "shooter", "megazillo::register_shooter", sizes=registry.exactly(192, 64), icon="mdi:rocket",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("console", "shadows", lower=True),
        cv.Optional("world"): registry.tour("belt", "hive", "clouds", "foundry"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
