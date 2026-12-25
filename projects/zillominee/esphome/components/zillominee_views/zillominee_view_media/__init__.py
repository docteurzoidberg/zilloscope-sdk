"""zillominee_media: the media mode's view. A record that turns with the track, its label in a colour drawn from the title or
the cover; the title crossing once when it changes; the progress on the bottom row; the volume for a moment after it
changed. For 35 x 25.

clock: true shows the time on the "nothing playing" screen (false by default)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_view("media", "zillominee_media", "zillominee::register_media_view", sizes=registry.exactly(35, 25),
                       schema=cv.Schema({cv.Optional("clock"): cv.boolean}))
