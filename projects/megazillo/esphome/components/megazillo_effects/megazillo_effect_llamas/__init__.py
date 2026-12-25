"""llamas: llamas graze under the Andes, a baby runs around its mother; every 32 s one gallops across the front, and may
fall on its nose, or comes right up to the glass and spits a jet of water, or blows a bubble of gum. Plain coats, and rare
ones (an Inca hat and blanket, a pinata, a shorn one, a fringe). For 192 x 64.

style: pixel (outlines and three tones, the default), wool (soft volumes) or weaving (the whole scene as an Andean
blanket).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "llamas", "megazillo::register_llamas", sizes=registry.exactly(192, 64), icon="mdi:image-filter-hdr",
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("pixel", "wool", "weaving", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
