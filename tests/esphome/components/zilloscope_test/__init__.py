"""Test project of the zilloscope core (test_project.h): screens, views and effects valid at any size, for the
native tests and the test display tests/esphome/devices/testbed.yaml."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]

_REGISTER = "zilloscope_test::test_project_register"
_SCREEN_OPTIONS = cv.Schema(
    {
        cv.Optional("color"): cv.hex_uint32_t,
        cv.Optional("duration_ms"): cv.positive_int,
        cv.Optional("label"): cv.string_strict,
    }
)

registry.register_screen("test_screen", _REGISTER, schema=_SCREEN_OPTIONS)
registry.register_notification("test_notification", _REGISTER)
registry.register_view("clock", "test_clock", _REGISTER)
registry.register_view("weather", "test_weather", _REGISTER)
registry.register_effect("sparks", _REGISTER)
registry.register_effect("fill", _REGISTER, schema=cv.Schema({cv.Optional("color"): cv.hex_uint32_t}))
registry.register_effect("tilt", _REGISTER, capabilities={"motion": registry.REQUIRED, "light": registry.OPTIONAL})
registry.register_effect("glow", _REGISTER, capabilities={"sd": registry.OPTIONAL})
registry.register_effect("roll", _REGISTER, capabilities={"motion": registry.REQUIRED})

CONFIG_SCHEMA = cv.Schema({})
