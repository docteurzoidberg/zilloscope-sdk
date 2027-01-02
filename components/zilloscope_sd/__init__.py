"""Binding of the sd capability (zilloscope: capabilities: sd): a memory card on the ESP-IDF's SDMMC host, 1 line, FAT.
ESPHome has no component for it: this one drives it, every access in a task of its own (sd_esphome.h). The capability
is present while a card is mounted; its images are the "sd" volume of the display's page (zilloscope_web storage
feature), the default one while the card is in. The card is never formatted. Device only: in the hardware YAML.

    zilloscope_sd:
      clk_pin: 1
      cmd_pin: 44
      d0_pin: 17
      d3_pin: 14          # held high: the card stays in SD mode

Its setup assistant (sd_setup.h, the display page's Setup tab) checks the card (mounted, unreadable, its file system,
size and free room), writes and reads a witness file, and ejects it. A check: nothing kept, so no calibration:.

The shared YAML says what of the card the display's page shows, in its Files tab, while the card is in:

    zilloscope:
      capabilities:
        sd:
          files: own          # the default; all: the display's own folder too; none: no tab

The packs of assets of the effects that say `assets: sd` are read from it into the PSRAM. Compiling writes them as they
go on the card, in card/zilloscope/assets/ of the build folder.
"""
import logging

import esphome.codegen as cg
from esphome.components.esp32 import add_idf_sdkconfig_option, include_builtin_idf_component
from esphome.components.zilloscope import capability, registry, zilloscope_ns
from esphome.components.zilloscope_web import ZilloscopeWebComponent
import esphome.config_validation as cv
from esphome import pins
from esphome.core import CORE
import esphome.final_validate as fv

CODEOWNERS = []
DEPENDENCIES = ["zilloscope", "zilloscope_web", "esp32"]
AUTO_LOAD = capability.auto_load

_LOGGER = logging.getLogger(__name__)

CONF_ZILLOSCOPE_WEB_ID = "zilloscope_web_id"
CONF_CLK_PIN = "clk_pin"
CONF_CMD_PIN = "cmd_pin"
CONF_D0_PIN = "d0_pin"
CONF_D3_PIN = "d3_pin"

CONF_FILES = "files"
FILES = ("own", "all", "none")
OPTIONS = cv.Schema({
    # What of the card the display's page shows, in its Files tab: the user's files, without the display's own folder
    # (zilloscope/); all of them, its folder too, whose files are only downloaded and deleted there; none: no tab.
    cv.Optional(CONF_FILES, default="own"): cv.one_of(*FILES, lower=True),
})

capability.declare("sd", label="SD CARD", options=OPTIONS, settings=lambda sd: {CONF_FILES: sd[CONF_FILES]},
                   undrawn=(CONF_FILES,), setup=True, routes=("files",), component=__name__,
                   tab=registry.Tab("Files", "The files of the memory card", name="files", volume="sd",
                                    module="files.js", view="zs-files",
                                    when=lambda sd: sd[CONF_FILES] != "none"))

SdBinding = zilloscope_ns.class_("SdBinding", capability.CapabilityBinding)

CONFIG_SCHEMA = capability.binding_schema(SdBinding, {
    cv.GenerateID(CONF_ZILLOSCOPE_WEB_ID): cv.use_id(ZilloscopeWebComponent),
    cv.Required(CONF_CLK_PIN): pins.internal_gpio_output_pin_number,
    cv.Required(CONF_CMD_PIN): pins.internal_gpio_output_pin_number,
    cv.Required(CONF_D0_PIN): pins.internal_gpio_output_pin_number,
    cv.Optional(CONF_D3_PIN, default=-1): cv.Any(cv.int_range(min=-1, max=-1), pins.internal_gpio_input_pin_number),
})


def _final_validate(config):
    capability.final_validate("sd")(config)
    full = fv.full_config.get()
    on_card = registry.assets_on_card(full)
    if on_card and "psram" not in full:
        raise cv.Invalid(f"effect type '{min(on_card)}': 'assets: sd' needs PSRAM (psram:), where its pack is loaded")
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    var = await capability.register_binding(config, "sd")
    web = await cg.get_variable(config[CONF_ZILLOSCOPE_WEB_ID])
    cg.add(var.set_pins(config[CONF_CLK_PIN], config[CONF_CMD_PIN], config[CONF_D0_PIN], config[CONF_D3_PIN]))
    cg.add(var.set_web(web))
    cg.add(web.add_storage_volume("sd", var.store(), True))  # before setup: the storage feature knows its volumes
    cg.add_define("USE_ZILLOSCOPE_SD")
    # ESPHome leaves these out of its builds: the SDMMC host and FAT
    for component in ("fatfs", "sdmmc", "esp_driver_sdmmc", "esp_driver_sdspi", "wear_levelling"):
        include_builtin_idf_component(component)
    # Long names (an image's id may take 9 characters, and .part begins with a dot), and opendir for the list
    add_idf_sdkconfig_option("CONFIG_FATFS_LFN_HEAP", True)
    add_idf_sdkconfig_option("CONFIG_VFS_SUPPORT_DIR", True)
    # Names in UTF-8: a file explorer shows the accents as they are
    add_idf_sdkconfig_option("CONFIG_FATFS_API_ENCODING_UTF_8", True)
    add_idf_sdkconfig_option("CONFIG_FATFS_API_ENCODING_ANSI_OEM", False)
    # Looking for a missing card every 2 s logs ESP-IDF's errors each time: the task silences their tags, which needs
    # the levels per tag (ESPHome builds ESP-IDF without them)
    add_idf_sdkconfig_option("CONFIG_LOG_DYNAMIC_LEVEL_CONTROL", True)
    add_idf_sdkconfig_option("CONFIG_LOG_TAG_LEVEL_IMPL_LINKED_LIST", True)
    add_idf_sdkconfig_option("CONFIG_LOG_TAG_LEVEL_IMPL_NONE", False)
    # The packs the card must have, as they go on it: its own folder zilloscope/assets/
    files = [file for file in registry.loaded_assets(CORE.config) if file.on_card]
    folder = CORE.relative_build_path("card", "zilloscope", "assets")
    registry.assets_module().write_files(folder, files)
    for file in files:
        _LOGGER.info("The memory card needs %s (%d bytes), written in %s", file.file_name, len(file.data), folder)
