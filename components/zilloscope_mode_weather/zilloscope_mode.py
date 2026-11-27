import esphome.config_validation as cv
from esphome.const import CONF_ENTITY_ID

from esphome.components.zilloscope import registry
from esphome.components.zilloscope_mode import add_mode, mode_schema, platform_name

DEPENDENCIES = ["zilloscope"]

CONF_LOW_ENTITY_ID = "low_entity_id"
CONF_HIGH_ENTITY_ID = "high_entity_id"


def _params(config):
    params = {"entity": config[CONF_ENTITY_ID]}
    if CONF_LOW_ENTITY_ID in config:
        params["low_entity"] = config[CONF_LOW_ENTITY_ID]
    if CONF_HIGH_ENTITY_ID in config:
        params["high_entity"] = config[CONF_HIGH_ENTITY_ID]
    return params


registry.register_mode_platform(
    platform_name(__name__), "weather", "zilloscope::zilloscope_mode_weather_register", _params
)

CONFIG_SCHEMA = mode_schema(
    "weather",
    {
        # weather.*: condition from its state, temperature from its attribute.
        cv.Required(CONF_ENTITY_ID): cv.entity_id,
        # Optional sensors of the day's low and high.
        cv.Optional(CONF_LOW_ENTITY_ID): cv.entity_id,
        cv.Optional(CONF_HIGH_ENTITY_ID): cv.entity_id,
    },
)


async def to_code(config):
    await add_mode(config)
