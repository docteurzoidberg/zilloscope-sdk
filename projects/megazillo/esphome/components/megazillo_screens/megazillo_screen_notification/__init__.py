"""megazillo_notification: the notifications. A band that says INFO, WARNING or ALERT, the text in white, still or scrolling
through once, the colour line. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_notification("megazillo_notification", "megazillo::register_notification_screen",
                               sizes=registry.exactly(192, 64))
