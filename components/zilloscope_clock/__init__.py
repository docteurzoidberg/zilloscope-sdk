"""Binding of the clock capability (zilloscope: capabilities: clock): a clock that keeps the time without the network,
any ESPHome time source of a chip (pcf85063, pcf8563, ds1307...). Present once it has given the system a valid time:
not with a halted oscillator (no battery, or a dead one), which ESPHome's drivers refuse to read. The display itself
needs nothing more: the time source sets the system clock, which its time_id (Home Assistant's) reads too. Device only:
in the hardware YAML.

    zilloscope_clock:
      time_id: rtc_time
"""
import esphome.codegen as cg
from esphome.components import time
from esphome.components.zilloscope import capability, zilloscope_ns
import esphome.config_validation as cv
from esphome.const import CONF_TIME_ID

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
AUTO_LOAD = capability.auto_load

capability.declare("clock", label="CLOCK", component=__name__)

ClockBinding = zilloscope_ns.class_("ClockBinding", capability.CapabilityBinding)

CONFIG_SCHEMA = capability.binding_schema(ClockBinding, {cv.Required(CONF_TIME_ID): cv.use_id(time.RealTimeClock)})
FINAL_VALIDATE_SCHEMA = capability.final_validate("clock")


async def to_code(config):
    var = await capability.register_binding(config, "clock")
    cg.add(var.set_time(await cg.get_variable(config[CONF_TIME_ID])))
