"""vu_meter: what the microphone hears, on the front of an old machine; the microphone is required. For 192 x 64.

style: dials (two needles, the level and its peak, and a red lamp when it is loud, the default) or cassette (a deck:
two bars of light, the last seconds, a counter, a tape drawn at the start, which stops when the room is quiet).
finish: of the dials only, random (drawn at the start, the default), cream, blue, green or night.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})


def _finish_of_the_dials(options):
    if options.get("style") == "cassette" and "finish" in options:
        raise cv.Invalid("vu_meter: finish is that of the dials, the cassette deck has none (its tape is drawn at the "
                         "start): remove finish, or style: cassette")
    return options


registry.register_effect(
    "vu_meter", "megazillo::register_vu_meter", sizes=registry.exactly(192, 64), icon="mdi:gauge",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("dials", "cassette", lower=True),
        cv.Optional("finish"): cv.one_of("random", "cream", "blue", "green", "night", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }).add_extra(_finish_of_the_dials),
    extensions={"mic": registry.REQUIRED})
