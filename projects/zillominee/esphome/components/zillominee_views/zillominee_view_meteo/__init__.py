"""zillominee_meteo: the weather mode's view. The animated icon of the condition on the left, the temperature on the right,
the colour line. For 35 x 25.

speed: pace of the icon, 1 = Megazillo's (2 by default).
temp_colors: the temperature's colours by steps, a list of {below: °C, color}, the last one without `below`."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})


@registry.option_kind("text", hint="below:#rrggbb;...;:#rrggbb (ascending, the last one without below)")
def _temp_colors(value):
    """The temperature's colours by steps: a list of {below: °C, color}, ascending, the last one without `below`
    (the warmest). Given to the C++ view as "below:#rrggbb;...;:#rrggbb"."""
    steps = cv.ensure_list(cv.Schema({cv.Optional("below"): cv.float_, cv.Required("color"): registry.color}))(value)
    if len(steps) < 2:
        raise cv.Invalid("temp_colors needs at least two steps")
    for i, step in enumerate(steps):
        last = i == len(steps) - 1
        if last == ("below" in step):
            raise cv.Invalid("every step of temp_colors but the last needs 'below:'; the last one has none")
        if 0 < i < len(steps) - 1 and step["below"] <= steps[i - 1]["below"]:
            raise cv.Invalid("the 'below:' thresholds of temp_colors must rise")
    return ";".join(f"{registry._option_text(s['below']) if 'below' in s else ''}:{s['color']}" for s in steps)


registry.register_view(
    "weather", "zillominee_meteo", "zillominee::register_weather_view", sizes=registry.exactly(35, 25),
    schema=cv.Schema({
        cv.Optional("speed"): registry.SPEED,
        cv.Optional("temp_colors"): _temp_colors,
    }))
