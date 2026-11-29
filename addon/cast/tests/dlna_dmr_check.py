#!/usr/bin/env python3
"""Checks zilloscope-cast's DLNA renderer the way Home Assistant's dlna_dmr integration uses it, with the same library
(async_upnp_client, at the version Home Assistant pins): SSDP discovery, the description, event subscriptions, then
play / pause / seek / stop with a video, a picture and a sound, as media_player.play_media does them.

The renderer must be running (zilloscope-cast serve). The media are made with ffmpeg and served over HTTP by this
script, as Home Assistant serves its media.

    python3 -m venv venv && venv/bin/pip install async-upnp-client==0.49.0
    venv/bin/python cast/tests/dlna_dmr_check.py [--location http://host:8772/description.xml]

Exit code: 0 when every check passes.
"""

import argparse
import asyncio
import socket
import subprocess
import sys
import tempfile
import time
from datetime import timedelta
from pathlib import Path

from aiohttp import web
from async_upnp_client.aiohttp import AiohttpNotifyServer, AiohttpRequester
from async_upnp_client.client_factory import UpnpFactory
from async_upnp_client.profiles.dlna import DmrDevice, PlayMode, TransportState
from async_upnp_client.search import async_search

RENDERER = "urn:schemas-upnp-org:device:MediaRenderer:1"
failures = []


def check(condition, label):
    print(f"  {'ok  ' if condition else 'FAIL'} {label}")
    if not condition:
        failures.append(label)


def local_ip():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.connect(("239.255.255.250", 1900))
        return s.getsockname()[0]


def free_port(ip):
    with socket.socket() as s:
        s.bind((ip, 0))
        return s.getsockname()[1]


async def discover(ip):
    found = []

    async def on_response(headers):
        if "zilloscope-cast/" in headers.get("SERVER", ""):
            found.append(headers["LOCATION"])

    started = time.monotonic()
    await async_search(on_response, timeout=2, search_target=RENDERER, source=(ip, 0))
    return (found[0] if found else None), time.monotonic() - started


def make_media(folder):
    def ffmpeg(name, args):
        subprocess.run(["ffmpeg", "-v", "error", "-y", *args.split(), str(folder / name)], check=True)

    ffmpeg("clip.mp4", "-f lavfi -i testsrc2=s=320x180:r=25:d=4 -pix_fmt yuv420p")
    ffmpeg("picture.png", "-f lavfi -i color=c=orange:s=640x480 -frames:v 1")
    ffmpeg("cover.jpg", "-f lavfi -i color=c=purple:s=300x300 -frames:v 1")
    ffmpeg("song.mp3", "-f lavfi -i sine=d=2")


async def serve_media(folder, ip):
    app = web.Application()
    app.router.add_static("/media", folder)
    runner = web.AppRunner(app)
    await runner.setup()
    port = free_port(ip)
    await web.TCPSite(runner, ip, port).start()
    return runner, f"http://{ip}:{port}/media"


class Events:
    """The transport states received by events (not by polling)."""

    def __init__(self):
        self.states = []
        self.changed = asyncio.Event()

    def on_event(self, service, variables):
        for variable in variables:
            if variable.name == "TransportState" and variable.value:
                self.states.append(variable.value)
                self.changed.set()

    async def wait(self, state, timeout=10.0):
        """Waits for `state` to come by event; the seconds it took, or None."""
        started = time.monotonic()
        while time.monotonic() - started < timeout:
            if self.states and self.states[-1] == state:
                return time.monotonic() - started
            self.changed.clear()
            try:
                await asyncio.wait_for(self.changed.wait(), timeout - (time.monotonic() - started))
            except TimeoutError:
                break
        return None


async def play_media(dmr, url, title, meta=None, upnp_class=None):
    """As homeassistant/components/dlna_dmr/media_player.py async_play_media does it (`upnp_class`: from the media
    type, MEDIA_UPNP_CLASS_MAP: "music" gives a musicTrack, which can carry a cover)."""
    metadata = await dmr.construct_play_media_metadata(
        media_url=url, media_title=title, override_upnp_class=upnp_class, meta_data=meta or {}
    )
    if dmr.can_stop:
        await dmr.async_stop()
    await dmr.async_set_transport_uri(url, title, metadata)
    if dmr.transport_state == TransportState.PLAYING:
        return
    await dmr.async_wait_for_can_play()
    await dmr.async_play()


def transport_status(dmr):
    return dmr._state_variable("AVT", "TransportStatus").value  # noqa: SLF001 (no public accessor)


async def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--location", help="description URL (else found by SSDP)")
    options = parser.parse_args()
    ip = local_ip()

    print("Discovery")
    location, took = await discover(ip)
    check(location is not None, f"found by SSDP M-SEARCH {RENDERER} in {took:.1f} s: {location}")
    location = options.location or location
    if not location:
        return 1

    requester = AiohttpRequester()
    factory = UpnpFactory(requester, non_strict=True)
    device = await factory.async_create_device(location)
    check(DmrDevice.is_profile_device(device), f"a DLNA DMR: {device.friendly_name} ({device.udn})")
    notify = AiohttpNotifyServer(requester, source=(ip, free_port(ip)))
    await notify.async_start_server()
    dmr = DmrDevice(device, notify.event_handler)
    events = Events()
    dmr.on_event = events.on_event
    await dmr.async_subscribe_services(auto_resubscribe=True)
    check(dmr.is_subscribed, "subscribed to the events of the three services")
    await dmr.async_update()

    print("Capabilities, as dlna_dmr reads them")
    sink = {p.split(":")[2] for p in dmr.sink_protocol_info}
    check({"video/mp4", "image/png", "image/jpeg", "audio/mpeg", "application/vnd.apple.mpegurl"} <= sink,
          f"media browser filter: {len(sink)} types")
    check(dmr.has_play_media and dmr.has_volume_level and dmr.has_volume_mute, "play_media, volume, mute")
    check(not (dmr.can_next or dmr.can_previous or dmr.has_presets), "no next, previous or presets")
    check(dmr.valid_play_modes <= {PlayMode.NORMAL}, "no shuffle or repeat")
    idle = (TransportState.NO_MEDIA_PRESENT, TransportState.STOPPED)  # STOPPED: a media left by an earlier run
    check(dmr.transport_state in idle, f"nothing playing ({dmr.transport_state.value})")

    folder = Path(tempfile.mkdtemp(prefix="zilloscope-dmr-check-"))
    make_media(folder)
    runner, base = await serve_media(folder, ip)

    print("Video, 4 s")
    await play_media(dmr, f"{base}/clip.mp4", "Clip")
    took = await events.wait("PLAYING")
    check(took is not None, f"PLAYING by event ({took or 0:.2f} s after Play)")
    await dmr.async_update()
    check(dmr.media_duration == 4, f"duration {dmr.media_duration} s")
    check(dmr.media_title == "Clip", f"title {dmr.media_title!r}")
    check(dmr.can_pause and dmr.can_seek_rel_time and dmr.can_stop, "pause, seek and stop offered")
    await asyncio.sleep(1.0)
    await dmr.async_update()
    check(dmr.media_position in (1, 2), f"position {dmr.media_position} s after 1 s")
    await dmr.async_pause()
    check(await events.wait("PAUSED_PLAYBACK") is not None, "PAUSED_PLAYBACK by event")
    await dmr.async_update()
    paused_at = dmr.media_position
    await asyncio.sleep(1.0)
    await dmr.async_update()
    check(dmr.media_position == paused_at, f"position holds at {paused_at} s while paused")
    await dmr.async_seek_rel_time(timedelta(seconds=2))
    await dmr.async_update()
    check(dmr.media_position == 2, f"seek while paused: position {dmr.media_position} s")
    await dmr.async_wait_for_can_play()
    await dmr.async_play()
    check(await events.wait("PLAYING") is not None, "PLAYING again by event")
    took = await events.wait("STOPPED", timeout=6)
    check(took is not None and 1.5 < took < 3.5, f"STOPPED by event at the end, {took or 0:.1f} s after resuming at 2 s")

    print("Picture")
    await play_media(dmr, f"{base}/picture.png", "Picture")
    check(await events.wait("PLAYING") is not None, "PLAYING by event")
    await dmr.async_update()
    check(not dmr.can_pause and not dmr.can_seek_rel_time and dmr.media_duration is None, "no pause, seek or length")
    await asyncio.sleep(1.5)
    check(events.states[-1] == "PLAYING", "still shown 1.5 s later")

    print("Sound with a cover in its metadata, 2 s")
    cover = {"album_art_uri": f"{base}/cover.jpg"}  # play_media's extra "thumb"
    await play_media(dmr, f"{base}/song.mp3", "Song", cover, "object.item.audioItem.musicTrack")
    check(await events.wait("PLAYING") is not None, "PLAYING by event (the picture before ended it: Stop first)")
    await dmr.async_update()
    check(dmr.media_image_url == f"{base}/cover.jpg", f"cover {dmr.media_image_url}")
    took = await events.wait("STOPPED", timeout=5)
    check(took is not None and 1.5 < took < 3.0, f"STOPPED by event after the sound, {took or 0:.1f} s")

    print("Sound without a cover")
    await play_media(dmr, f"{base}/song.mp3", "Song")
    check(await events.wait("STOPPED") is not None, "STOPPED")
    await asyncio.sleep(0.3)
    await dmr.async_update()
    check(transport_status(dmr) == "ERROR_OCCURRED", f"TransportStatus {transport_status(dmr)}")

    print("Volume (kept, no sound)")
    await dmr.async_set_volume_level(0.3)
    await dmr.async_mute_volume(True)
    await asyncio.sleep(0.3)
    check(dmr.volume_level == 0.3 and dmr.is_volume_muted, f"volume {dmr.volume_level}, muted {dmr.is_volume_muted}")

    await dmr.async_unsubscribe_services()
    await notify.async_stop_server()
    await runner.cleanup()
    print(f"\n{'All checks pass' if not failures else f'{len(failures)} check(s) failed'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(asyncio.run(main()))
