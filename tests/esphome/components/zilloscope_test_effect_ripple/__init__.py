"""ripple: rings going out from the centre, at any size. The test project's effect in a component of its own, the form of
an effect: everything about it is in its folder, its code (ripple.h, ripple.cpp), its options and its icon here, its
tests in tests/ (which ESPHome leaves out, it compiles the files at the root of a component only).

speed: pace of the rings, 1 = a ring every 2 s."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("ripple", "zilloscope_test::register_ripple", icon="mdi:radar",
                         schema=cv.Schema({cv.Optional("speed"): registry.SPEED}))
