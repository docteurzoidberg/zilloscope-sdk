"""Screens of the Zillominee (35 x 25): one per slot and the views of its clock and weather modes, registered in
the zilloscope registry, redrawn at step Z3 of PLAN-ZILLOMINEE.md (screens.h)."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope", "zillominee_effects"]  # its drawing kit (kit.h), shared with the effects

_REGISTER = "zillominee::zillominee_screens_register"
_SIZE = registry.exactly(35, 25)

for _slot in ("splash", "waiting", "ota", "stream_waiting", "stream_remote"):
    registry.register_screen(f"zillominee_{_slot}", _REGISTER, sizes=_SIZE, slots=(_slot,))
# Notifications (notification.h): banner (Megazillo's), icon or big; the colour line.
# Offline (offline.h, mirrors only): mast (Megazillo's), unplugged or no_signal; the unlit colour line.
registry.register_screen(
    "zillominee_offline",
    _REGISTER,
    sizes=_SIZE,
    slots=("offline",),
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("mast", "unplugged", "no_signal", lower=True),
        cv.Optional("scroller"): cv.boolean,
    }),
)
registry.register_notification(
    "zillominee_notification",
    _REGISTER,
    sizes=_SIZE,
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("banner", "icon", "big", lower=True),
        cv.Optional("scroller"): cv.boolean,
    }),
)


def _color(value):
    """A colour as 0xRRGGBB (a number in YAML) or "#RRGGBB", given to the C++ as "#RRGGBB"."""
    if isinstance(value, str):
        text = value.strip().lstrip("#")
        if text.lower().startswith("0x"):
            text = text[2:]
        try:
            value = int(text, 16)
        except ValueError as err:
            raise cv.Invalid(f"expected a colour as 0xRRGGBB or '#RRGGBB', got '{value}'") from err
    value = cv.int_range(min=0, max=0xFFFFFF)(value)
    return f"#{value:06x}"


# The clock view (clock_view.h): digital (Megazillo's clock) or analog (a dial), its colours, the colour line.
registry.register_view(
    "clock",
    "zillominee_clock",
    _REGISTER,
    sizes=_SIZE,
    schema=cv.Schema({
        cv.Optional("style"): cv.one_of("digital", "analog", lower=True),
        cv.Optional("hour_color"): _color,
        cv.Optional("min_color"): _color,
        cv.Optional("date_color"): _color,
        cv.Optional("second_color"): _color,
        cv.Optional("scroller"): cv.boolean,
    }),
)
registry.register_view("weather", "zillominee_meteo", _REGISTER, sizes=_SIZE)

CONFIG_SCHEMA = cv.Schema({})
