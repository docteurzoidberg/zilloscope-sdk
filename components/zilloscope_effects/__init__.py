"""Effects of a zilloscope display, shown by its effects mode (zilloscope_mode_effects). Each entry is an effect
type, brought by the project (registry.register_effect), with its name, seen by Home Assistant, and its options:

    zilloscope_effects:
      - fire: { name: feu, speed: 15 }
      - aquarium: { name: aquarium }
      - fighters: { name: fighters, assets: sd }   # its pack of assets on the memory card, not in the firmware

assets: (flash, the default, or sd) is an option of every effect with a pack of assets (registry.assets_place); sd
needs the sd capability, and PSRAM on the device.
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_NAME

from esphome.components.zilloscope import CONF_ZILLOSCOPE_ID, ZilloscopeComponent, item_name, registry

CODEOWNERS = []
DEPENDENCIES = ["zilloscope"]
# The components that bring the chosen effect types (registry.auto_load).
AUTO_LOAD = registry.auto_load([], lambda config: [entry[CONF_EFFECT] for entry in config])

CONF_EFFECT = "effect"


def _effect_entry(value):
    if not isinstance(value, dict) or len(value) != 1:
        raise cv.Invalid("expected one effect type with its options, e.g. '- fire: { name: feu }'")
    (effect_type, options), = value.items()
    options = dict(options or {})
    common = cv.Schema(
        {
            cv.GenerateID(CONF_ZILLOSCOPE_ID): cv.use_id(ZilloscopeComponent),
            cv.Required(CONF_NAME): item_name,
            cv.Optional(registry.CONF_ASSETS): cv.string_strict,
        },
        extra=cv.ALLOW_EXTRA,
    )(options)
    rest = {k: v for k, v in common.items() if k not in (CONF_ZILLOSCOPE_ID, CONF_NAME, registry.CONF_ASSETS)}
    effect = registry.type_ref(registry.KIND_EFFECT)({"type": effect_type, **rest})
    entry = {CONF_ZILLOSCOPE_ID: common[CONF_ZILLOSCOPE_ID], CONF_NAME: common[CONF_NAME], CONF_EFFECT: effect}
    if registry.CONF_ASSETS in common:  # apart from the options: neither the effect nor the fingerprint knows it
        entry[registry.CONF_ASSETS] = registry.assets_place(effect["type"], common[registry.CONF_ASSETS])
    return entry


CONFIG_SCHEMA = cv.ensure_list(_effect_entry)


async def to_code(config):
    for entry in config:
        core = await cg.get_variable(entry[CONF_ZILLOSCOPE_ID])
        effect = entry[CONF_EFFECT]
        registry.emit_register(core, effect["kind"], effect["type"])
        cg.add(core.add_effect(entry[CONF_NAME], effect["type"], registry.params_expression(effect["options"])))
