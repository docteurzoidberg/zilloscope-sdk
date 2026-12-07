"""Binding of the sound_level capability (zilloscope: capabilities: sound_level): a microphone's sound level, from any
ESPHome sensor in dBFS (0 is the loudest the microphone takes, quieter is negative), usually the rms sensor of
ESPHome's sound_level component over a microphone. Present while the sensor has a value. The level goes to the effects
at each step; it is not reflected in the mirrors (decision 7). Device only: in the hardware YAML.

    zilloscope_sound_level:
      sensor_id: room_sound
"""
import esphome.codegen as cg
from esphome.components import sensor
from esphome.components.zilloscope import capability, zilloscope_ns
import esphome.config_validation as cv
from esphome.const import CONF_SENSOR_ID

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
AUTO_LOAD = capability.auto_load

capability.declare("sound_level", label="MIC", component=__name__)

SoundLevelBinding = zilloscope_ns.class_("SoundLevelBinding", capability.CapabilityBinding)

CONFIG_SCHEMA = capability.binding_schema(SoundLevelBinding, {cv.Required(CONF_SENSOR_ID): cv.use_id(sensor.Sensor)})
FINAL_VALIDATE_SCHEMA = capability.final_validate("sound_level")


async def to_code(config):
    var = await capability.register_binding(config, "sound_level")
    cg.add(var.set_sensor(await cg.get_variable(config[CONF_SENSOR_ID])))
