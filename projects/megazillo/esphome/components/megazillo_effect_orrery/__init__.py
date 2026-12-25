"""orrery: the Solar System, from body to body. For 192 x 64.

style: journey (from the whole system down to a body, its moons and three figures, then back, 16.5 s each, the
default) or orbit (a probe around a world that fills the bottom of the display, from sunrise to the lights of the
cities, 14 s each).
planet: tour (each in turn, the default) or the one to stay with; sun in the journey alone, moon in the orbit alone.
hud: the marks, the names and the figures, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

_PLANETS = ("mercury", "venus", "earth", "mars", "jupiter", "saturn", "uranus", "neptune", "pluto")
_BODIES = {"journey": ("sun", *_PLANETS), "orbit": (*_PLANETS, "moon")}


def _body_of_its_style(options):
    """The Sun has no low orbit, and the journey only passes by the Moon."""
    style, planet = options.get("style", "journey"), options.get("planet", "tour")
    if planet != "tour" and planet not in _BODIES[style]:
        raise cv.Invalid(f"orrery: the {style} style has no {planet}; its bodies: {', '.join(_BODIES[style])}, "
                         f"or tour for each in turn")
    return options


registry.register_effect(
    "orrery", "megazillo::register_orrery", sizes=registry.exactly(192, 64), icon="mdi:orbit",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("journey", "orbit", lower=True),
        cv.Optional("planet"): registry.tour("sun", *_PLANETS, "moon"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }).add_extra(_body_of_its_style))
