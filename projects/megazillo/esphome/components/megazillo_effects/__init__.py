"""Effects of Megazillo (192 x 64), registered in the zilloscope registry; they are moving, one by one, each to a
component of its own (megazillo_effect_<type>). Each effect here has its own files (<type>.cpp,
<type>.h) and registration function (megazillo::register_<type>): the device compiles only the effects its YAML names,
the simulator all of them (its test bench)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]

_SIZE = registry.exactly(192, 64)
_effect = registry.effects_of("megazillo", _SIZE, __name__)


FILTER_SOURCE_FILES = registry.source_filter(__name__)

# fretboard: notes of five colours come down the neck of a guitar and are struck on the beat, before a band on its
# stage; it plays by itself, a song every 50 s. orientation: vertical (the default: the neck in perspective in the
# middle, the band on both sides) or horizontal (the neck along the display, the notes from the right, the band above).
# stage: tour (club, arena, festival in turn, the default) or the one to stay on. hud: the score, the multiplier, the
# streak, the needle and the calls, on by default (the title and the result stay without it). speed: pace of the whole
# scene, 1 = as designed.
_effect("fretboard", cv.Schema({
    cv.Optional("orientation"): cv.one_of("vertical", "horizontal", lower=True),
    cv.Optional("stage"): registry.tour("club", "arena", "festival"),
    cv.Optional("hud"): cv.boolean,
    cv.Optional("speed"): registry.SPEED,
}), sources=["fretboard_song.cpp", "fretboard_song.h", "fretboard_stage.cpp", "fretboard_stage.h",
             "fretboard_neck.cpp", "fretboard_neck.h", "fretboard_art.h"])

# war_room: the end of the world. style: phosphor (a green phosphor screen, the default: DEFCON 5 to 1, missiles over the map
# of the world, a mushroom cloud, GAME OVER; a round every 42 s), cinema (a red alert and its countdown, the launch of a
# missile, its fall on a city; 43.5 s) or archive (the same launch and city on an old brown reel, after its leader; 34.5 s).
# speed: pace of the whole scene, 1 = as designed.
_effect("war_room", cv.Schema({
    cv.Optional("style"): cv.one_of("phosphor", "cinema", "archive", lower=True),
    cv.Optional("speed"): registry.SPEED,
}), sources=["war_room_kit.cpp", "war_room_kit.h", "war_room_film.cpp", "war_room_film.h", "war_room_art.h"])

# ducks: cartoon ducks, by themselves. style: pond (a mother and her ducklings, the default), bath (rubber ducks on the
# waves of a bathtub), dance (a troupe under a mirror ball), squadron (in formation over the fields) or popart (large
# portraits that talk in turn). ducks: how many of them, 2 to 9, 6 by default (the ducklings of the pond; at most 7 in the
# dance; 2 to 6 portraits). costume: random (the default: each its own), none, or the one they all wear. quack: what they
# say, quack (the default), coin (in French) or none. gags: on by default, what happens to them every 10 to 13 s (the pond,
# the squadron), the large wave of the bath, the wave of the dancers, the portraits that look away. speed: pace of the
# whole scene, 1 = as designed. Three options are not of every style, and are refused in the others: plumage, mixed by
# default or the one of all of them (not popart, which has its inks); time, cycling by default (a day in 96 s) or an hour
# that stays (pond, squadron); bubbles, 0 to 30, 14 by default (bath).
_DUCKS_OPTIONS_OF = {"plumage": ("pond", "bath", "dance", "squadron"), "time": ("pond", "squadron"),
                     "bubbles": ("bath",)}


def _ducks_options(options):
    style = options.get("style", "pond")
    for option, styles in _DUCKS_OPTIONS_OF.items():
        if option in options and style not in styles:
            raise cv.Invalid(f"ducks: the {style} style has no {option}, only {', '.join(styles)}: remove it")
    return options


_effect("ducks", cv.Schema({
    cv.Optional("style"): cv.one_of("pond", "bath", "dance", "squadron", "popart", lower=True),
    cv.Optional("ducks"): cv.int_range(2, 9),
    cv.Optional("plumage"): cv.one_of("mixed", "yellow", "white", "mallard", "pink", "blue", lower=True),
    cv.Optional("costume"): cv.one_of("random", "none", "party", "crown", "top_hat", "pirate", "cap", "propeller",
                                      "viking", "santa", "bow", "shades", lower=True),
    cv.Optional("time"): cv.one_of("cycling", "day", "sunset", "night", lower=True),
    cv.Optional("quack"): cv.one_of("quack", "coin", "none", lower=True),
    cv.Optional("gags"): cv.boolean,
    cv.Optional("bubbles"): cv.int_range(0, 30),
    cv.Optional("speed"): registry.SPEED,
}).add_extra(_ducks_options), sources=["ducks_kit.cpp", "ducks_kit.h", "ducks_figure.cpp", "ducks_figure.h",
                                       "ducks_scenes.h", "ducks_pond.cpp", "ducks_bath.cpp", "ducks_dance.cpp",
                                       "ducks_squadron.cpp", "ducks_popart.cpp"])

# sweep: a bar of light sweeping across the display and back.
# speed: pace of the sweep, 1 = one way and back in 4 s.
_effect("sweep", cv.Schema({cv.Optional("speed"): registry.SPEED}))

CONFIG_SCHEMA = cv.Schema({})
