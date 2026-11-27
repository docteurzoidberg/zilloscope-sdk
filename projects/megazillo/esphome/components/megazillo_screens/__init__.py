"""Screens of Megazillo (192 x 64), ported from its own firmware (step M2 of PLAN-SOCLE-COMMUN.md): one per slot, the
notification screen and the views of its clock and weather modes, registered in the zilloscope registry (screens.h,
registry.cpp). Splash: the falling title; waiting: the radar."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
AUTO_LOAD = ["megazillo_effects"]  # palette.h, shared with the effects

_REGISTER = "megazillo::megazillo_screens_register"
_SIZE = registry.exactly(192, 64)

for _slot in ("splash", "waiting", "ota", "stream_waiting", "stream_remote", "offline"):
    registry.register_screen(f"megazillo_{_slot}", _REGISTER, sizes=_SIZE, slots=(_slot,))
registry.register_notification("megazillo_notification", _REGISTER, sizes=_SIZE)
registry.register_view("clock", "megazillo_clock", _REGISTER, sizes=_SIZE)
registry.register_view("weather", "megazillo_weather", _REGISTER, sizes=_SIZE)

CONFIG_SCHEMA = cv.Schema({})
