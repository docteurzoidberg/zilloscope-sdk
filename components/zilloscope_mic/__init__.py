"""Binding of the mic capability (zilloscope: capabilities: mic): a microphone's sound level, from any
ESPHome sensor in dBFS (0 is the loudest the microphone takes, quieter is negative), usually the rms sensor of
ESPHome's sound_level component over a microphone. Present while the sensor has a value. The level goes to the effects
at each step; it is not reflected in the mirrors (decision 7). Device only: in the hardware YAML.

    zilloscope_mic:
      sensor_id: room_sound

Its setup assistant (mic_setup.h, the display page's Setup tab) measures the room's quiet (the floor) and a loud noise
(the ceiling): the effects then get the level between them, 0 to 1 (Sensed::loudness). calibration: keeps them in the
YAML, as the page gives the line, and setup_state: says where they come from:

      calibration: { floor: -58.5, ceiling: -18.0 }
      setup_state:
        name: Mic setup
"""
import esphome.codegen as cg
from esphome.components import sensor
from esphome.components.zilloscope import capability, zilloscope_ns
import esphome.config_validation as cv
from esphome.const import CONF_SENSOR_ID

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
AUTO_LOAD = capability.auto_load

capability.declare("mic", label="MIC", setup=True, component=__name__)

CONF_CALIBRATION = capability.CONF_CALIBRATION
MIN_RANGE = 10.0  # dB, mic_setup.h: kMinRange


def _decibels(value):
    """A level in dBFS: -58.5, or -58.5dB."""
    if isinstance(value, str) and value.strip().lower().endswith("db"):
        value = value.strip()[:-2]
    return cv.float_range(min=-120, max=0)(cv.float_(value))


def _check_range(config):
    """The calibration's ceiling at least MIN_RANGE above its floor, as the assistant takes them."""
    calibration = config.get(CONF_CALIBRATION, {})
    floor, ceiling = calibration.get("floor"), calibration.get("ceiling")
    if (floor is None) != (ceiling is None):
        raise cv.Invalid("calibration: floor and ceiling go together")
    if floor is not None and ceiling < floor + MIN_RANGE:
        raise cv.Invalid(f"calibration: the ceiling ({ceiling} dBFS) must be at least {MIN_RANGE:g} dB above the "
                         f"floor ({floor} dBFS)")
    return config

MicBinding = zilloscope_ns.class_("MicBinding", capability.CapabilityBinding)

CONFIG_SCHEMA = cv.All(
    capability.binding_schema(MicBinding, {cv.Required(CONF_SENSOR_ID): cv.use_id(sensor.Sensor)},
                              calibration={"floor": _decibels, "ceiling": _decibels}),
    _check_range,
)
FINAL_VALIDATE_SCHEMA = capability.final_validate("mic")


async def to_code(config):
    var = await capability.register_binding(config, "mic")
    cg.add(var.set_sensor(await cg.get_variable(config[CONF_SENSOR_ID])))
