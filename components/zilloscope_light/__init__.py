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
from esphome.const import CONF_BRIGHTNESS, CONF_SENSOR_ID

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
AUTO_LOAD = capability.auto_load

CONF_CURVE = "curve"
CONF_LUX = "lux"
CONF_SMOOTHING = "smoothing"
CONF_HYSTERESIS = "hysteresis"
CONF_FLOOR = "floor"


def _increasing_lux(points):
    luxes = [point[CONF_LUX] for point in points]
    if any(b <= a for a, b in zip(luxes, luxes[1:])):
        raise cv.Invalid("the curve's points go by increasing lux")
    return points


# The capability's options in the shared YAML: its automatic brightness (auto_brightness.h, its rule in
# light_extension.h). With a curve, the illuminance sets the brightness, Home Assistant's Brightness number its ceiling.
OPTIONS = cv.Schema(
    {
        cv.Optional(CONF_CURVE): cv.All(
            cv.ensure_list(
                cv.Schema({cv.Required(CONF_LUX): cv.float_range(min=0), cv.Required(CONF_BRIGHTNESS): cv.percentage})
            ),
            cv.Length(min=1, max=8),
            _increasing_lux,
        ),
        cv.Optional(CONF_SMOOTHING, default="10s"): cv.positive_time_period_milliseconds,
        cv.Optional(CONF_HYSTERESIS, default="5%"): cv.percentage,
        cv.Optional(CONF_FLOOR, default="0%"): cv.percentage,
    }
)


def curve_setting(light):
    """The curve as the extension parses it (auto_brightness.h, parse_auto_brightness):
    "lux:percent,...;smoothing_ms;hysteresis;floor", percentages from 0 to 100; "" without a curve."""
    if not light.get(CONF_CURVE):
        return ""

    def number(value):
        return f"{round(float(value), 3):g}"

    points = ",".join(f"{number(p[CONF_LUX])}:{number(p[CONF_BRIGHTNESS] * 100)}" for p in light[CONF_CURVE])
    smoothing = light[CONF_SMOOTHING]
    smoothing_ms = int(getattr(smoothing, "total_milliseconds", smoothing))
    return f"{points};{smoothing_ms};{number(light[CONF_HYSTERESIS] * 100)};{number(light[CONF_FLOOR] * 100)}"


def settings(light):
    """The extension's settings (light_extension.h): its curve, none without one."""
    curve = curve_setting(light)
    return {"curve": curve} if curve else {}


capability.declare("light", label="LIGHT", options=OPTIONS, settings=settings, component=__name__)

LightBinding = zilloscope_ns.class_("LightBinding", capability.CapabilityBinding)

CONFIG_SCHEMA = capability.binding_schema(LightBinding, {cv.Required(CONF_SENSOR_ID): cv.use_id(sensor.Sensor)})
FINAL_VALIDATE_SCHEMA = capability.final_validate("light")


async def to_code(config):
    var = await capability.register_binding(config, "light")
    cg.add(var.set_sensor(await cg.get_variable(config[CONF_SENSOR_ID])))
