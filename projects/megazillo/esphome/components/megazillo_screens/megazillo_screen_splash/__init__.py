"""megazillo_splash: the screen at power-on, played whole (5.6 s). The nine letters of MEGAZILLO fall and stomp in, an
atomic wave throws sparks through the title, the tagline types itself out. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("megazillo_splash", "megazillo::register_splash_screen", sizes=registry.exactly(192, 64),
                         slots=("splash",))
