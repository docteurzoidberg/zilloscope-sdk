"""zillominee_flights: the flights mode's view. For 35 x 25.

card (the default): a small departure board.
radar: true: the scope instead, and the flyover of an aircraft that passes over the home. Never both: 35 x 25 has no
room."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})


class _FlightsOptions(cv.Schema):
    """The view's options: the card or the radar, never both nor none."""

    def __call__(self, data):
        data = super().__call__(data)
        radar, card = data.get("radar"), data.get("card")
        if radar and card:
            raise cv.Invalid("zillominee_flights draws the card or the radar, not both: 'radar' and 'card' cannot both "
                             "be true")
        if radar is False and card is False:
            raise cv.Invalid("zillominee_flights draws the card or the radar: 'radar' and 'card' cannot both be false")
        radar = bool(radar) or card is False
        return {**data, "radar": radar, "card": not radar}


registry.register_view("flights", "zillominee_flights", "zillominee::register_flights_view",
                       sizes=registry.exactly(35, 25),
                       schema=_FlightsOptions({cv.Optional("radar"): cv.boolean, cv.Optional("card"): cv.boolean}))
