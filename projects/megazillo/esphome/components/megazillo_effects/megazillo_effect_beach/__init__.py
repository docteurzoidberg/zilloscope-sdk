"""beach: rest by the sea. Nessie goes by once a minute, dressed otherwise every time: a tartan beret, her baby, sunglasses
and a rubber ring, or nothing. For 192 x 64.

scene: cove (a day in three minutes, from noon to a night by the fire, a llama in a hammock, the default), sky (a lagoon
from above, the swell, parasols) or waterline (half in the water, corals below).
speed: pace of the whole scene, 1 = as designed."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect(
    "beach", "megazillo::register_beach", sizes=registry.exactly(192, 64), icon="mdi:beach",
    schema=cv.Schema({
        cv.Optional("scene"): cv.one_of("cove", "sky", "waterline", lower=True),
        cv.Optional("speed"): registry.SPEED,
    }))
