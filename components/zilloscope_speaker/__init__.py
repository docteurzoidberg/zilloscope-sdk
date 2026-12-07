"""Binding of the speaker capability (zilloscope: capabilities: speaker): the sounds the core asks for (its SOUND events,
by the rule of the shared YAML: which notification types sound, the quiet hours) played as announcements by a speaker
media player of ESPHome (media_player: platform: speaker), which is also Home Assistant's media player. Each
notification type plays a file built into the firmware (file: an id of the media player's files:) or a URL (url:, the
player downloads it: Home Assistant's /local/ folder, say). A type without a sound stays silent. Device only: in the
hardware YAML.

    zilloscope_speaker:
      media_player_id: speaker_player
      sounds:
        alert: { file: chime_alert }
        info: { url: http://homeassistant.local:8123/local/zilloscope/info.flac }

Its setup assistant (speaker_setup.h, the display page's Setup tab) tries each sound and sets the chimes' volume, for
them only (the player's announcement volume while a chime plays, the YAML's given back after); calibration: keeps it in
the YAML, as the page gives the line, and setup_state: says where it comes from:

      calibration: { volume: 40 }
      setup_state:
        name: Speaker setup
"""
import esphome.codegen as cg
from esphome.components import audio
from esphome.components.speaker.media_player import SpeakerMediaPlayer
from esphome.components.zilloscope import NOTIFICATION_TYPES, capability, zilloscope_ns
import esphome.config_validation as cv
from esphome.const import CONF_FILE, CONF_ID, CONF_URL
from esphome.core import CORE

CODEOWNERS = []
DEPENDENCIES = ["zilloscope", "media_player"]

CONF_MEDIA_PLAYER_ID = "media_player_id"
CONF_SOUNDS = "sounds"

CONF_NOTIFICATIONS = "notifications"
CONF_QUIET_HOURS = "quiet_hours"

# The capability's options in the shared YAML: its rule (speaker_extension.h), the notification types that sound (all by default), never during the quiet hours. What each one plays is the binding's (below).
OPTIONS = cv.Schema(
    {
        cv.Optional(CONF_NOTIFICATIONS, default=NOTIFICATION_TYPES): cv.ensure_list(
            cv.one_of(*NOTIFICATION_TYPES, lower=True)
        ),
        cv.Optional(CONF_QUIET_HOURS): cv.Schema(
            {cv.Required("from"): cv.time_of_day, cv.Required("to"): cv.time_of_day}
        ),
    }
)


def settings(speaker):
    """The extension's settings (speaker_extension.h): the mask of the notification types that sound (bit n for
    NOTIFICATION_TYPES[n]; all by default), and the quiet hours in minutes of the day, when there are some."""
    names = speaker.get(CONF_NOTIFICATIONS, NOTIFICATION_TYPES)
    found = {"notifications": sum(1 << NOTIFICATION_TYPES.index(name) for name in set(names))}
    quiet = speaker.get(CONF_QUIET_HOURS)
    if quiet:
        found["quiet_from_min"] = quiet["from"]["hour"] * 60 + quiet["from"]["minute"]
        found["quiet_to_min"] = quiet["to"]["hour"] * 60 + quiet["to"]["minute"]
    return found


capability.declare("speaker", label="SPEAKER", options=OPTIONS, settings=settings, setup=True, component=__name__)

SpeakerBinding = zilloscope_ns.class_("SpeakerBinding", capability.CapabilityBinding)

SOUND_SCHEMA = cv.All(
    cv.Schema({cv.Optional(CONF_FILE): cv.use_id(audio.AudioFile), cv.Optional(CONF_URL): cv.url}),
    cv.has_exactly_one_key(CONF_FILE, CONF_URL),
)

def _volume(value):
    """The chimes' volume as the assistant keeps it, in percent: 40, or 40%."""
    if isinstance(value, str) and value.strip().endswith("%"):
        value = value.strip()[:-1]
    return cv.float_range(min=0, max=100)(cv.float_(value))


def _announcement_volume(player_id):
    """The announcement_volume of the media player `player_id` in the YAML (0 to 1), None without one."""
    for player in CORE.config.get("media_player", []) if CORE.config else []:
        if str(player.get(CONF_ID)) == str(player_id):
            return player.get("announcement_volume")
    return None


CONFIG_SCHEMA = capability.binding_schema(
    SpeakerBinding,
    {
        cv.Required(CONF_MEDIA_PLAYER_ID): cv.use_id(SpeakerMediaPlayer),
        cv.Optional(CONF_SOUNDS, default={}): cv.Schema(
            {cv.Optional(name): SOUND_SCHEMA for name in NOTIFICATION_TYPES}
        ),
    },
    calibration={"volume": _volume},
)
FINAL_VALIDATE_SCHEMA = capability.final_validate("speaker")


async def to_code(config):
    var = await capability.register_binding(config, "speaker")
    cg.add(var.set_player(await cg.get_variable(config[CONF_MEDIA_PLAYER_ID])))
    announcement = _announcement_volume(config[CONF_MEDIA_PLAYER_ID])
    if announcement is not None:
        cg.add(var.set_announcement_volume(announcement))
    for name, sound in config[CONF_SOUNDS].items():
        if CONF_FILE in sound:
            cg.add(var.add_file(name, await cg.get_variable(sound[CONF_FILE])))
        else:
            cg.add(var.add_url(name, sound[CONF_URL]))
