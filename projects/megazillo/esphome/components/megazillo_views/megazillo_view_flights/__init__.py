"""megazillo_flights: the flights mode's view. For 192 x 64.

radar, card (both true by default, at least one): both, the radar 64 x 64 and the cards of the closest aircraft; the radar
alone, on the whole width; the card alone, as a departure board."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})


class _FlightsOptions(cv.Schema):
    """The view's options: refused when both are off."""

    def __call__(self, data):
        data = super().__call__(data)
        if not data["radar"] and not data["card"]:
            raise cv.Invalid("megazillo_flights draws the radar, the card or both: 'radar' and 'card' cannot both be "
                             "false")
        return data


registry.register_view("flights", "megazillo_flights", "megazillo::register_flights_view",
                       sizes=registry.exactly(192, 64),
                       schema=_FlightsOptions({cv.Optional("radar", default=True): cv.boolean,
                                               cv.Optional("card", default=True): cv.boolean}))
