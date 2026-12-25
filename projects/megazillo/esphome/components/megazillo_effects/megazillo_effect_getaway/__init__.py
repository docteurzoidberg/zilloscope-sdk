"""getaway: a city seen from the sky, whose buildings lean as the eye goes by, and a car on the run: the alarm, up to
four stars, the police, a helicopter, a road block to leap over, the paint shop. Another job every 50 s; nobody is
hurt. For 192 x 64.

time: day (the default), night or cycling (a whole day in two jobs).
zoom_level: 0.5 (more city, more cars) to 1.5, 1 by default, or dynamic (the faster the car, the higher the eye).
district: tour (the three in turn, the default) or the one to stay in.
hud: the stars, the money and the pager, on by default.
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})


@registry.option_kind("choice", choices=["dynamic", *(f"{tenth / 10:g}" for tenth in range(5, 16))])
def _zoom_level(value):
    """A number, or dynamic; the C++ reads the text. The test bench offers a few of the numbers."""
    text = str(value).lower()
    if text == "dynamic":
        return text
    try:
        zoom = float(text)
    except ValueError:
        zoom = 0
    if not 0.5 <= zoom <= 1.5:
        raise cv.Invalid(f"zoom_level: {value} is not dynamic nor a number from 0.5 to 1.5")
    return f"{zoom:g}"


registry.register_effect(
    "getaway", "megazillo::register_getaway", sizes=registry.exactly(192, 64), icon="mdi:car-sports",
    schema=cv.Schema({
        cv.Optional("time"): cv.one_of("day", "night", "cycling", lower=True),
        cv.Optional("zoom_level"): _zoom_level,
        cv.Optional("district"): registry.tour("downtown", "suburbs", "harbour"),
        cv.Optional("hud"): cv.boolean,
        cv.Optional("speed"): registry.SPEED,
    }))
