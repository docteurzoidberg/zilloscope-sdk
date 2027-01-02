"""An extension without hardware for the tests (PLAN-EXTENSIONS): compiled by its block in the shared YAML, it brings a
text sensor, a number, a sensor, a declared setting and a service, made by the core from the declaration below
(extension.py on the device, the simulator from gen_config). test_extension.h is its C++: the service's text shown by
the text sensor and its length in bytes by the sensor, the number's value echoed back, the setting kept by the display.
It also brings a tab to the display's page, whose view is its own (web/test-view.ts, built as test.js), and a setup assistant (setup.h) of two
steps whose result, an offset, is kept by the display; its text sensor setup_state says where the offset comes from.
Its route, POST /zilloscope/test_echo, gives back the body it gets.

    zilloscope_test_extension:
      echo: { name: Test echo }
      level: { name: Test level }
      echo_length: { name: Test echo length }
      threshold: { name: Test threshold, initial_value: 25 }
      setup_state: { name: Test setup state }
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
        registry.Entity("echo_length", "sensor", icon="mdi:ruler", unit="bytes"),
        registry.Entity("threshold", "number", icon="mdi:tune-vertical", entity_category="config", min=0, max=100,
                        step=5, setting=True, initial=20),
        registry.Entity("setup_state", "text_sensor", icon="mdi:tune-variant", entity_category="diagnostic"),
    ),
    services=(registry.Service("test_echo", (("text", "string"),)),),
    tab=registry.Tab("Test", "The test extension's tab: an extension brings a tab to the display's page.",
                     module="test.js", view="zs-test"),
    setup=True,
    routes=("test_echo",),
)

CONFIG_SCHEMA = registry.extension_schema(EXTENSION)


async def to_code(config):
    """Nothing of its own: the core registers and adds the extension, and makes its entities and services."""
