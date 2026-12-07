"""An extension without hardware for the tests (PLAN-EXTENSIONS): compiled by its block in the shared YAML, it brings a
text sensor, a number and a service, made by the core from the declaration below (extension.py on the device, the
simulator from gen_config). test_extension.h is its C++: the service's text shown by the text sensor, the number's
value echoed back.

    zilloscope_test_extension:
      echo: { name: Test echo }
      level: { name: Test level }
"""
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]

EXTENSION = registry.register_extension(
    "test",
    register="zilloscope_test::test_extension_register",
    entities=(
        registry.Entity("echo", "text_sensor", icon="mdi:message-reply-text"),
        registry.Entity("level", "number", icon="mdi:counter", min=0, max=10, step=1),
    ),
    services=(registry.Service("test_echo", (("text", "string"),)),),
)

CONFIG_SCHEMA = registry.extension_schema(EXTENSION)


async def to_code(config):
    """Nothing of its own: the core registers and adds the extension, and makes its entities and services."""
