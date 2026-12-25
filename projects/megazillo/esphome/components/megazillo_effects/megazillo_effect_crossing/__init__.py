"""crossing: animals who cross roads, rails and rivers by themselves, a round every 30 s; whoever is bumped flies off
and starts again. For 192 x 64.

animals: how many cross, random (another number each round, the default) or 1 to 10.
place: tour (country, city, jungle, winter in turn, the default) or the one to stay in.
hud: a dot for each animal, which takes its colour once it is home, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})


@registry.option_kind("choice", choices=["random", *(str(n) for n in range(1, 11))])
def _animals(value):
    """How many animals cross: a number or its text, as YAML gives both, or random; the C++ reads the text."""
    text = str(value).lower()
    if text not in _animals.zs_option["choices"]:
        raise cv.Invalid(f"animals: {value} is not random nor a whole number from 1 to 10")
    return text


registry.register_effect(
    "crossing", "megazillo::register_crossing", sizes=registry.exactly(192, 64), icon="mdi:duck",
    schema=cv.Schema({
        cv.Optional("animals"): _animals,
        cv.Optional("place"): registry.tour("country", "city", "jungle", "winter"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
