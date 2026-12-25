"""megazillo_media: the media mode's view. The cover on the left; on the right the player, the title, the artist, the album
and the progress; the volume for a moment after it changed; the colour line. For 192 x 64.

clock: true shows the time on the "nothing playing" screen (false by default)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_view("media", "megazillo_media", "megazillo::register_media_view", sizes=registry.exactly(192, 64),
                       schema=cv.Schema({cv.Optional("clock"): cv.boolean}))
