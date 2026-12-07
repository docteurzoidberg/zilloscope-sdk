"""Binding of the presence capability (zilloscope: capabilities: presence): whether someone is there, from any ESPHome
binary sensor (a radar's presence: ld2410, ld2450, ld6004...; a PIR; a sensor of another device through
packet_transport; a Home Assistant binary sensor). Present once the sensor has a state. Its rule (when_absent:) is the
shared YAML's, played by its extension (presence_extension.h). Device only: in the hardware YAML.

    zilloscope_presence:
      binary_sensor_id: radar_presence

Its setup assistant (presence_setup.h, the display page's Setup tab) shows the sensor live, to check it, and sets the
delay after which the display goes dark without anyone, in the place of when_absent: after; calibration: keeps it in
the YAML (seconds, or a time: 5min), as the page gives the line, and setup_state: says where it comes from:

      calibration: { after: 300 }
      setup_state:
        name: Presence setup
"""
import esphome.codegen as cg
from esphome.components import binary_sensor
from esphome.components.zilloscope import capability, zilloscope_ns
import esphome.config_validation as cv

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
AUTO_LOAD = ["binary_sensor"]

CONF_BINARY_SENSOR_ID = "binary_sensor_id"

CONF_WHEN_ABSENT = "when_absent"
CONF_AFTER = "after"
CONF_ACTION = "action"

# The capability's options in the shared YAML: its rule (presence_extension.h), dark after that long without
# anyone, lit again when someone comes back (not after a switch off by hand). screen_off is its only action yet.
OPTIONS = cv.Schema(
    {
        cv.Optional(CONF_WHEN_ABSENT): cv.Schema(
            {
                cv.Required(CONF_AFTER): cv.All(
                    cv.positive_time_period_milliseconds, cv.Range(min=cv.TimePeriod(seconds=1))
                ),
                cv.Optional(CONF_ACTION, default="screen_off"): cv.one_of("screen_off", lower=True),
            }
        ),
    }
)


def settings(presence):
    """The extension's settings (presence_extension.h): the absence that darkens the display, none without a rule."""
    absent = presence.get(CONF_WHEN_ABSENT)
    if not absent:
        return {}
    after = absent[CONF_AFTER]
    return {"absent_off_ms": int(getattr(after, "total_milliseconds", after))}


capability.declare("presence", label="PRESENCE", options=OPTIONS, settings=settings, setup=True, component=__name__)


def _after(value):
    """The assistant's delay, in seconds as it keeps it (presence_setup.h): 300, or a time (5min); 0: never."""
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        seconds = float(value)
    else:
        period = cv.positive_time_period_milliseconds(value)
        seconds = period.total_milliseconds / 1000
    return cv.float_range(min=0, max=24 * 3600)(seconds)

PresenceBinding = zilloscope_ns.class_("PresenceBinding", capability.CapabilityBinding)

CONFIG_SCHEMA = capability.binding_schema(
    PresenceBinding,
    {cv.Required(CONF_BINARY_SENSOR_ID): cv.use_id(binary_sensor.BinarySensor)},
    calibration={CONF_AFTER: _after},
)
FINAL_VALIDATE_SCHEMA = capability.final_validate("presence")


async def to_code(config):
    var = await capability.register_binding(config, "presence")
    cg.add(var.set_sensor(await cg.get_variable(config[CONF_BINARY_SENSOR_ID])))
