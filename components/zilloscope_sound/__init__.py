"""Binding of the sound capability (zilloscope: capabilities: sound): the sounds the core asks for (its SOUND events,
by the rule of the shared YAML: which notification types sound, the quiet hours) played as announcements by a speaker
media player of ESPHome (media_player: platform: speaker), which is also Home Assistant's media player. Each
notification type plays a file built into the firmware (file: an id of the media player's files:) or a URL (url:, the
player downloads it: Home Assistant's /local/ folder, say). A type without a sound stays silent. Device only: in the
hardware YAML.

    zilloscope_sound:
      media_player_id: speaker_player
      sounds:
        alert: { file: chime_alert }
        info: { url: http://homeassistant.local:8123/local/zilloscope/info.flac }
"""
import esphome.codegen as cg
from esphome.components import audio
from esphome.components.speaker.media_player import SpeakerMediaPlayer
from esphome.components.zilloscope import NOTIFICATION_TYPES, capability, zilloscope_ns
import esphome.config_validation as cv
from esphome.const import CONF_FILE, CONF_URL

CODEOWNERS = []
DEPENDENCIES = ["zilloscope", "media_player"]

CONF_MEDIA_PLAYER_ID = "media_player_id"
CONF_SOUNDS = "sounds"

SoundBinding = zilloscope_ns.class_("SoundBinding", capability.CapabilityBinding)

SOUND_SCHEMA = cv.All(
    cv.Schema({cv.Optional(CONF_FILE): cv.use_id(audio.AudioFile), cv.Optional(CONF_URL): cv.url}),
    cv.has_exactly_one_key(CONF_FILE, CONF_URL),
)

CONFIG_SCHEMA = capability.binding_schema(
    SoundBinding,
    {
        cv.Required(CONF_MEDIA_PLAYER_ID): cv.use_id(SpeakerMediaPlayer),
        cv.Optional(CONF_SOUNDS, default={}): cv.Schema(
            {cv.Optional(name): SOUND_SCHEMA for name in NOTIFICATION_TYPES}
        ),
    },
)
FINAL_VALIDATE_SCHEMA = capability.final_validate("sound")


async def to_code(config):
    var = await capability.register_binding(config)
    cg.add(var.set_player(await cg.get_variable(config[CONF_MEDIA_PLAYER_ID])))
    for name, sound in config[CONF_SOUNDS].items():
        if CONF_FILE in sound:
            cg.add(var.add_file(name, await cg.get_variable(sound[CONF_FILE])))
        else:
            cg.add(var.add_url(name, sound[CONF_URL]))
