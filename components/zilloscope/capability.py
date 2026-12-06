"""What the bindings of the capabilities share (capability_esphome.h): one flat component per capability,
zilloscope_<capability>, in the device's hardware YAML. A binding needs its capability enabled in the shared YAML
(zilloscope: capabilities:), which the simulator and the mirrors read too; the binding itself is the device's only.

    zilloscope_light:
      sensor_id: room_lux
      present:
        name: Light sensor present
"""
import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import CONF_ID
import esphome.final_validate as fv

from . import CONF_CAPABILITIES, CONF_ZILLOSCOPE_ID, ZilloscopeComponent, zilloscope_ns

CONF_PRESENT = "present"

CapabilityBinding = zilloscope_ns.class_("CapabilityBinding", cg.Component, cg.Parented.template(ZilloscopeComponent))


def binding_schema(cls, extra):
    """The schema of a binding: its id, the display's, an optional diagnostic binary sensor that says whether the
    capability is present, and its own options."""
    return cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(cls),
            cv.GenerateID(CONF_ZILLOSCOPE_ID): cv.use_id(ZilloscopeComponent),
            cv.Optional(CONF_PRESENT): binary_sensor.binary_sensor_schema(
                entity_category="diagnostic", icon="mdi:check-circle-outline"
            ),
            **extra,
        }
    ).extend(cv.COMPONENT_SCHEMA)


def auto_load(config):
    """AUTO_LOAD of a binding: binary_sensor only for its diagnostic sensor."""
    return ["binary_sensor"] if CONF_PRESENT in config else []


def final_validate(capability):
    """FINAL_VALIDATE_SCHEMA of a binding: its capability enabled in the shared YAML."""

    def validate(config):
        block = fv.full_config.get().get("zilloscope", {})
        if capability not in block.get(CONF_CAPABILITIES, {}):
            raise cv.Invalid(f"zilloscope_{capability} binds the capability {capability}, which the display does not "
                             f"enable: add it to zilloscope: capabilities: ({capability}: {{}}) in the shared YAML")
        return config

    return validate


async def register_binding(config):
    """The binding's C++ object, a component whose parent is the display; its diagnostic sensor if any."""
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_ZILLOSCOPE_ID])
    if CONF_PRESENT in config:
        sensor = await binary_sensor.new_binary_sensor(config[CONF_PRESENT])
        cg.add(var.set_present_sensor(sensor))
    return var
