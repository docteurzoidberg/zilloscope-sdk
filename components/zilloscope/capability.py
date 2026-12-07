"""What the capabilities share: one flat component per capability, zilloscope_<capability>, which declares the
capability's extension (declare(): its options in the shared YAML, zilloscope: capabilities: <capability>:, which the
simulator and the mirrors read too) and binds it to the device's hardware in its hardware YAML
(capability_esphome.h). A binding needs its capability enabled in the shared YAML; the binding itself is the device's
only.

    zilloscope_light:
      sensor_id: room_lux
      present:
        name: Light sensor present
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
import esphome.final_validate as fv

from . import CONF_CAPABILITIES, CONF_ZILLOSCOPE_ID, ZilloscopeComponent, extension, registry, zilloscope_ns

CONF_PRESENT = "present"

CapabilityBinding = zilloscope_ns.class_("CapabilityBinding", cg.Component, cg.Parented.template(ZilloscopeComponent))


# Every capability's entity, in its binding: whether the capability is present (the binding's own diagnostic).
PRESENT = registry.Entity(CONF_PRESENT, "binary_sensor", icon="mdi:check-circle-outline", entity_category="diagnostic",
                          in_binding=True)


def declare(name, *, label, options=None, entities=(), services=(), settings=None, component):
    """Declares a capability's extension (registry.register_extension): its options in the shared YAML (a schema),
    its label on the unavailable screen, its entities (present, then its own, declared in its block of the shared
    YAML) and services, its settings (what its implementation gets of its options), and its C++ implementation,
    zilloscope::<name>_extension_register (<name>_extension.h in the component)."""
    return registry.register_extension(name, capability=True, label=label, options=options,
                                       entities=(PRESENT, *entities), services=services, settings=settings,
                                       register=f"zilloscope::{name}_extension_register", component=component)


def binding_schema(cls, extra):
    """The schema of a binding: its id, the display's, an optional diagnostic binary sensor that says whether the
    capability is present, and its own options."""
    return cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(cls),
            cv.GenerateID(CONF_ZILLOSCOPE_ID): cv.use_id(ZilloscopeComponent),
            cv.Optional(CONF_PRESENT): extension.entity_schema(PRESENT),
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


async def register_binding(config, capability):
    """The binding's C++ object, a component whose parent is the display; its diagnostic sensor if any; and the
    registration of the capability's extension (extension.h), which the controller creates for a bound capability."""
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_ZILLOSCOPE_ID])
    parent = await cg.get_variable(config[CONF_ZILLOSCOPE_ID])
    registry.emit_register_function(parent, registry.extension(capability).register)
    if CONF_PRESENT in config:
        await extension.new_entity(parent, capability, PRESENT, config[CONF_PRESENT])
    return var
