"""mosaic: small pictures repeated over the display, one after the other. The test project's effect with a pack of assets
(components/zilloscope/assets.h): its pictures are drawn by art/make_assets.py into mosaic.zsp, which the core compiles in
and the effect reads in place."""
import esphome.config_validation as cv
from esphome.components.zilloscope import registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
CONFIG_SCHEMA = cv.Schema({})

registry.register_effect("mosaic", "zilloscope_test::register_mosaic", icon="mdi:view-grid", assets="mosaic.zsp")
