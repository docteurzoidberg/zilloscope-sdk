"""Binding of the presence capability (zilloscope: capabilities: presence): whether someone is there, from any ESPHome
binary sensor (a radar's presence: ld2410, ld2450, ld6004...; a PIR; a sensor of another device through
packet_transport; a Home Assistant binary sensor). Present once the sensor has a state. Its rule (when_absent:) is the
shared YAML's, played by the controller. Device only: in the hardware YAML.

    zilloscope_presence:
      binary_sensor_id: radar_presence
"""
import esphome.codegen as cg
from esphome.components import binary_sensor
from esphome.components.zilloscope import capability, zilloscope_ns
import esphome.config_validation as cv

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
AUTO_LOAD = ["binary_sensor"]

CONF_BINARY_SENSOR_ID = "binary_sensor_id"

PresenceBinding = zilloscope_ns.class_("PresenceBinding", capability.CapabilityBinding)

CONFIG_SCHEMA = capability.binding_schema(
    PresenceBinding, {cv.Required(CONF_BINARY_SENSOR_ID): cv.use_id(binary_sensor.BinarySensor)}
)
FINAL_VALIDATE_SCHEMA = capability.final_validate("presence")


async def to_code(config):
    var = await capability.register_binding(config)
    cg.add(var.set_sensor(await cg.get_variable(config[CONF_BINARY_SENSOR_ID])))
