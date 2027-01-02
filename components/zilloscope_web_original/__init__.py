"""ESPHome's own web interface (its v3 page) in a tab of the display's page, for what the page does not draw itself. Absent
unless its block is there, 25 KB of firmware; the page's Logs and ESPHome tabs are there without it. In the device's YAML
(the simulator has no ESPHome web server to show):

    zilloscope_web:
      esphome_ui: true          # the default: ESPHome's web server, which the interface talks to
    zilloscope_web_original:

The script of the interface is the one of the installed ESPHome, taken from its embedded page when the firmware is built:
it follows ESPHome's version, and its rules of web/original-view.ts are to be checked against each new one.
"""
import gzip
from pathlib import Path
import re

from esphome.components.zilloscope import registry
import esphome.config_validation as cv
import esphome.final_validate as fv

CODEOWNERS = []
DEPENDENCIES = ["zilloscope", "zilloscope_web"]


def v3_script() -> bytes:
    """The <script type=module> of the installed ESPHome's embedded v3 page (INDEX_GZ of server_index_v3.h)."""
    import esphome.components.web_server as web_server

    path = Path(web_server.__file__).parent / "server_index_v3.h"
    match = re.search(r"constexpr uint8_t INDEX_GZ\[\] PROGMEM = \{(.*?)\};", path.read_text(encoding="utf-8"), re.S)
    if match is None:
        raise cv.Invalid(f"{path} changed: no INDEX_GZ array (remove zilloscope_web_original: to build without it)")
    page = gzip.decompress(bytes(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", match.group(1))))
    scripts = re.findall(rb"<script type=module[^>]*>(.*?)</script>", page, re.S)
    if len(scripts) != 1:
        raise cv.Invalid(f"{path} changed: {len(scripts)} module scripts in its page, 1 expected "
                         "(remove zilloscope_web_original: to build without it)")
    return scripts[0]


EXTENSION = registry.register_extension(
    "web_original",
    tab=registry.Tab("ESPHome v3", "ESPHome's own interface", name="original", module="original.js",
                     view="zs-original", scripts=(("esphome", v3_script),)),
    component=__name__,
)

CONFIG_SCHEMA = registry.extension_schema(EXTENSION)


def _final_validate(config):
    if not fv.full_config.get()["zilloscope_web"]["esphome_ui"]:
        raise cv.Invalid("ESPHome's interface talks to its web server: it needs esphome_ui: true (zilloscope_web)")


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    """Nothing of its own: zilloscope_web serves the tab's view and script."""
