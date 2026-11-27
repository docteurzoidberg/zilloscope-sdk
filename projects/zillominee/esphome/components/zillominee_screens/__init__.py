"""Screens of the Zillominee (35 x 25): one per slot and the views of its clock and weather modes, registered in
the zilloscope registry. First version (PLAN-ZILLOMINEE.md, step Z1), redrawn at step Z3."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope", "zillominee_effects"]  # its drawing kit (kit.h), shared with the effects

_REGISTER = "zillominee::zillominee_screens_register"
_SIZE = registry.exactly(35, 25)

for _slot in ("splash", "waiting", "ota", "stream_waiting", "stream_remote", "offline"):
    registry.register_screen(f"zillominee_{_slot}", _REGISTER, sizes=_SIZE, slots=(_slot,))
registry.register_notification("zillominee_notification", _REGISTER, sizes=_SIZE)
registry.register_view("clock", "zillominee_clock", _REGISTER, sizes=_SIZE)
registry.register_view("weather", "zillominee_meteo", _REGISTER, sizes=_SIZE)

CONFIG_SCHEMA = cv.Schema({})
