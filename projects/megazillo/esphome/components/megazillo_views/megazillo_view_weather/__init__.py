"""megazillo_weather: the weather mode's view. The animated icon of the condition on the left; the temperature, the
condition, the day's low and high on the right; the colour line. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_view("weather", "megazillo_weather", "megazillo::register_weather_view", sizes=registry.exactly(192, 64))
