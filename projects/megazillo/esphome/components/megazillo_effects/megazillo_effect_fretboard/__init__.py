"""fretboard: notes of five colours come down the neck of a guitar and are struck on the beat, before a band on its
stage; it plays by itself, a song every 50 s. For 192 x 64.

orientation: vertical (the neck in perspective in the middle, the band on both sides, the default) or horizontal (the
neck along the display, the notes from the right, the band above).
stage: tour (club, arena, festival in turn, the default) or the one to stay on.
hud: the score, the multiplier, the streak, the needle and the calls, on by default (the title and the result stay
without it).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "fretboard", "megazillo::register_fretboard", sizes=registry.exactly(192, 64), icon="mdi:guitar-electric",
    schema=cv.Schema({
        cv.Optional("orientation"): cv.one_of("vertical", "horizontal", lower=True),
        cv.Optional("stage"): registry.tour("club", "arena", "festival"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
