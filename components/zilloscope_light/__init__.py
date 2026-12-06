"""Binding of the light capability (zilloscope: capabilities: light): the illuminance, from any ESPHome sensor in
lux (bh1750, veml7700, tsl2591, a sensor of another device through packet_transport, a Home Assistant sensor...).
Present while the sensor has a value; a sensor that stops sending can be made to give NAN after a while with its
own `timeout:` filter. Device only: in the hardware YAML.

    zilloscope_light:
      sensor_id: room_lux
"""
import esphome.codegen as cg
from esphome.components import sensor
from esphome.components.zilloscope import capability, zilloscope_ns
import esphome.config_validation as cv
from esphome.const import CONF_SENSOR_ID

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
AUTO_LOAD = capability.auto_load

LightBinding = zilloscope_ns.class_("LightBinding", capability.CapabilityBinding)

CONFIG_SCHEMA = capability.binding_schema(LightBinding, {cv.Required(CONF_SENSOR_ID): cv.use_id(sensor.Sensor)})
FINAL_VALIDATE_SCHEMA = capability.final_validate("light")


async def to_code(config):
    var = await capability.register_binding(config)
    cg.add(var.set_sensor(await cg.get_variable(config[CONF_SENSOR_ID])))
