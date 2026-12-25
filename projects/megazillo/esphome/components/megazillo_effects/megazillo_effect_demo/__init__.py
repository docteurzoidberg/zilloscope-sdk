"""demo: what computers showed off with, a chapter of 10 s each. For 192 x 64.

style: home (the home computer, the default: copper bars and their logo, words that wave, a texture that turns and
zooms, solids, a ball that bounces, beads, a twister, circles) or pc (a tunnel, a flight over a land, a knot of
metal, a plate under two lamps, a cloud of dots).
chapter: tour (those of the style in turn, the default) or the one to stay in, of that style.
text: the words of copper and scroller, a greeting by default: at most 255 signs; capitals (small letters become
capitals), digits and . , : ! ? - ' * (a star) < (a heart) @ (a face), a blank for any other sign, an accented letter
too. A chapter has the time for about 40 of them, and goes on with the next ones when it comes back.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

_CHAPTERS = {
    "home": ("copper", "scroller", "rotozoom", "solids", "ball", "beads", "twister", "circles"),
    "pc": ("tunnel", "land", "knot", "bump", "dots"),
}


@registry.option_kind("text", hint="capitals, digits, . , : ! ? - ' * < @, 255 at most")
def _words(value):
    value = cv.string(value)
    if len(value) > 255:
        raise cv.Invalid(f"text: {len(value)} signs, 255 at most")
    return value


def _chapter_of_its_style(options):
    style, chapter = options.get("style", "home"), options.get("chapter", "tour")
    if chapter != "tour" and chapter not in _CHAPTERS[style]:
        other = next(name for name, chapters in _CHAPTERS.items() if chapter in chapters)
        raise cv.Invalid(f"demo: {chapter} is not a chapter of the style {style} (tour, "
                         f"{', '.join(_CHAPTERS[style])}): take one of them, or style: {other}")
    return options


registry.register_effect(
    "demo", "megazillo::register_demo", sizes=registry.exactly(192, 64), icon="mdi:desktop-classic",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of(*_CHAPTERS, lower=True),
        cv.Optional("chapter"): registry.tour(*_CHAPTERS["home"], *_CHAPTERS["pc"]),
        cv.Optional("text"): _words,
        cv.Optional("speed"): registry.SPEED,
    }).add_extra(_chapter_of_its_style))
