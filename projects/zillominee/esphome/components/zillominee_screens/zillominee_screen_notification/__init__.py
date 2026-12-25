"""zillominee_notification: the notifications, their text in white. For 35 x 25.

style: banner (a band in the type's colour, the default), icon (a 7 x 7 icon on top) or big (the text at twice the size,
framed by the type's colour).
scroller: the colour line along the bottom edge (true by default)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_notification(
    "zillominee_notification", "zillominee::register_notification_screen", sizes=registry.exactly(35, 25),
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("banner", "icon", "big", lower=True),
        cv.Optional("scroller"): cv.boolean,
    }))
