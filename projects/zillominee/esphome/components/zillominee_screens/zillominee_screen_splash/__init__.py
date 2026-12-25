"""zillominee_splash: the screen at power-on, played whole (5 s). ZILLO then MINEE stomp in letter by letter, an atomic wave
throws sparks, the colour bar, a dissolve. For 35 x 25."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_screen("zillominee_splash", "zillominee::register_splash_screen",
                         sizes=registry.exactly(35, 25), slots=("splash",))
