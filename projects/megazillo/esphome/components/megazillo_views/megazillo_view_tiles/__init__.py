"""megazillo_tiles: the tiles mode's view. The 48 x 48 icon on the left with the page dots under it; on the right one row as
large as it fits, or two rows with their gauges; the colour line. For 192 x 64."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

# traits: what it draws, checked against the items (components/zilloscope_mode_tiles/tiles_config.py).
registry.register_view(
    "tiles", "megazillo_tiles", "megazillo::register_tiles_view", sizes=registry.exactly(192, 64),
    traits={
        "icon_size": 48, "rows": 2, "styles": ("value", "gauge"),
        "on_change": ("none", "roll", "count", "flash", "bounce", "celebrate"), "change_ms": 1800,
    })
