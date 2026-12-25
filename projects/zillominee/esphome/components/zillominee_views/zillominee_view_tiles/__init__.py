"""zillominee_tiles: the tiles mode's view, one value at a time. The 8 x 8 icon on top, the value under it with its gauge,
its label below; the page dots down the right edge. For 35 x 25."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

# traits: what it draws, checked against the items (components/zilloscope_mode_tiles/tiles_config.py). An item of two
# rows shows them in turn.
registry.register_view(
    "tiles", "zillominee_tiles", "zillominee::register_tiles_view", sizes=registry.exactly(35, 25),
    traits={
        "icon_size": 8, "rows": 2, "styles": ("value", "gauge"),
        "on_change": ("none", "roll", "count", "flash"), "change_ms": 900,
    })
