# Zilloscope cast

A service that makes the display a cast target for Home Assistant (DLNA renderer, decoding by ffmpeg) and sends the
frames over E1.31 to the relay, or to the device without a relay, like any sender. No call to HA nor to the device's
API: the device switches to stream mode by itself.

Written in Rust, independent of the relay (no shared crate): the E1.31 sender, the ffmpeg player and the DLNA
renderer. It runs with the relay in the "Zilloscope Cast" add-on (`../zilloscope_cast/`, `DOCS.md`), one renderer
per display: a static binary built on the PC (`tools/build_addon.py`), ffmpeg 6.1.2 from Alpine 3.22 in the image;
log tagged `[cast]` (`ZS_LOG_TAG`).

## E1.31 sender

- **Packets**: E1.31-2025, table 4-1 (`addon/common/src/e131.rs`, shared with the relay, which reads them). The display's pixels on universes of 170 RGB LEDs from
  `universe`, index = y × width + x, as the device's receiver; the last universe carries the rest (for 192 × 64: 73
  universes, 48 LEDs in the last one). Source name "Zilloscope cast", priority `priority` (150 by default, 200 at
  most), one sequence counter per universe.
- **CID**: drawn at the first start and kept in `data_dir/cid` (`/data` in the add-on, `~/.local/share/zilloscope-cast`
  otherwise): the relay and the device recognise the same source from one start to the next.
- **Still picture, pause**: a new picture goes out three times (one per frame period), then once a second while it
  does not change (§6.6.2), within the receivers' 2.5 s timeout: one packet per universe and per second for a still
  picture.
- **End**: three `Stream_Terminated` packets per universe, with the last values (§6.2.6): the device and the relay let
  go at once.
- **Send errors**: counted, the first one written to the log; a network that drops for a while does not stop the
  stream.
- **Identical frames**: a frame equal to the previous one counts as unchanged (a still scene of a video costs what a
  still picture costs).

## ffmpeg player

`src/player.rs`: ffprobe says what the media is, ffmpeg decodes it, sizes it to the display according to `fit`,
resamples it to `fps` and writes raw RGB on its output, read frame by frame.

| Media | Recognised by ffprobe | Playback |
|---|---|---|
| video (file, HTTP, HLS) | video stream | in real time until the end; resumed at a position (`-ss`) if the duration is known |
| animated GIF | `gif` format, more than one frame | in a loop |
| picture (PNG, JPEG, one-frame GIF) | `image2` or `*_pipe` format, one-frame GIF | one frame, held until stopped |
| audio with cover art | `attached_pic` video stream | the cover, for the length of the audio |
| audio without cover art | no video stream | the cover from the DLNA metadata (`upnp:albumArtURI`), for the length of the audio; without it, the error "nothing to show" |

- **Pace**: kept by the service, not by `-re`. Since ffmpeg 6.1, `-re` sends the first 0.5 seconds at once
  (`-readrate_initial_burst`): a burst of frames and a jump on screen. ffmpeg waits on the full pipe; each frame goes
  out on time, and a late source (network) starts again from where it is, without catching up.
- **Framing**: `fit` (the whole media, black bars), `fill` (the whole display, cropped), `stretch` (distorted);
  `area` downscaling.
- **Position**: start + frames read / `fps`; duration from ffprobe. Network: 10 s without data make the playback fail
  (`-rw_timeout`), 15 s for ffprobe.
- **Errors**: the last error line of ffmpeg or ffprobe is passed on as it is, to the log and in the DLNA state
  (`TransportStatus` `ERROR_OCCURRED`).
- **Interrupted reads**: a command can arrive in the middle of a frame; the read of a frame resumes where it was
  (cancellation-safe read), without shifting the stream.

## DLNA renderer

`zilloscope-cast serve`: a UPnP MediaRenderer:1 written for this service (no renderer crate handles event
subscriptions); HTTP by axum on `http_port`, like the relay.

| Part | File | Role |
|---|---|---|
| discovery | `src/ssdp.rs` | group 239.255.255.250:1900: `NOTIFY ssdp:alive` at start then every 10 min (`max-age` 1800), `byebye` when stopping; answers `M-SEARCH` with the address of the interface that reaches the requester |
| descriptions | `src/description.rs` | the device (`/description.xml`, UDN = `uuid:` + CID), and the three services, reduced to the actions supported |
| commands | `src/renderer.rs` | SOAP actions → answer and command for the engine (no network, tested on its own) |
| engine | `src/engine.rs` | task that plays one media at a time: play, pause, resume, seek, stop; state published |
| events | `src/gena.rs`, `src/dmr.rs` | `SUBSCRIBE`, renewal, `UNSUBSCRIBE`; `LastChange` of AVTransport and RenderingControl at each change; one sending task per subscription |

| Action | Effect |
|---|---|
| `SetAVTransportURI` | keeps the URL and the DIDL-Lite metadata (title, cover); stops the current media |
| `Play` | starts playback (state `TRANSITIONING` while ffprobe runs), or resumes after a pause |
| `Pause` | stops ffmpeg and holds the last frame; not for a still picture |
| `Seek` (`REL_TIME`) | restarts ffmpeg at the position; only for a video of known duration |
| `Stop`, end of the media | end of the stream (`Stream_Terminated`), state `STOPPED` |
| `GetVolume`, `SetVolume`, `GetMute`, `SetMute` | value kept and returned, nothing else (no sound) |

- **What HA offers**: the `dlna_dmr` integration derives its buttons from the description (no next, no previous, no
  presets, no shuffle) and from `CurrentTransportActions` according to the state: `Play,Stop` when stopped,
  `Pause,Stop,Seek` while playing a video, `Stop` for a picture. Never empty: `async_upnp_client` reads an empty list
  as "everything".
- **Formats announced** (`GetProtocolInfo`): 20 types listed one by one (video, HLS, pictures, audio for the cover);
  HA's media browser only keeps the types announced exactly, without wildcards.
- **Positions**: never sent by event (the standard excludes them); HA asks for them (`GetPositionInfo`).
- **Log**: one line per command (media, play, pause, seek, stop), none for the regular polling; URLs are written
  without their query, where HA puts its signature (`authSig`, valid for 24 h).
- **Media served**: ffmpeg reads the given URL; an MP4 with its index at the end needs a server that accepts `Range`
  requests (HA does; `python -m http.server` does not).
- **Exposed to the network** (no authentication, as any DLNA renderer), and bounded so:
  - media: `http://` and `https://` only (`SetAVTransportURI` answers 714 otherwise, the cover is dropped);
    ffprobe and ffmpeg get `-protocol_whitelist http,https,tcp,tls,crypto` for them (an HLS playlist cannot point to
    a file) and run as the user nobody when the service runs as root; the `play` command of the PC keeps files;
  - HTTP: the server shared with the relay (`addon/common/src/http.rs`): a request's headers within 10 s, 64 connections at once;
  - requests: 64 KB of body at most; XML nested 32 levels at most (`xml::MAX_DEPTH`), deeper is refused before it
    can exhaust the stack;
  - events: a callback only to the address the `SUBSCRIBE` came from, 4 at most; 16 subscriptions per service (a
    new one ends the oldest); 16 notifications queued per subscription, the newer dropped beyond;
  - the media's URL in events, `GetMediaInfo` and `GetPositionInfo`: without HA's `authSig`;
  - SSDP: one answer per address and per second, 32 waiting at most, sent by one task.

## Settings

`/data/options.json` (the add-on's options), then the `ZS_CAST_<NAME>` variables; an empty value is ignored.

In the add-on, the displays are the `displays` list (`../zilloscope_cast/DOCS.md`): one renderer per display, each in
its own process (`ZS_CAST_DISPLAY`: 0, 1…), which casts to the add-on's relay (`127.0.0.1:listen_port`) on its
display's input universes, on port `http_port` + its rank, and keeps its CID in `data_dir/<name>`. Outside the
add-on, a single renderer, set as follows:

| Option | Default | Role |
|---|---|---|
| `name` | Zilloscope | name shown in HA and the apps (the renderer's `friendlyName`) |
| `target` | none | `host[:port]`: the relay, or the device without a relay (port 5568 by default) |
| `universe`, `width`, `height` | 1, 192, 64 | as the relay and the device's receiver |
| `priority` | 150 | sACN priority (the standard's default: 100) |
| `fps` | 30 | frames per second |
| `fit` | `fit` | framing: `fit`, `fill` or `stretch` |
| `http_port` | 8772 | renderer: descriptions, commands and events (SSDP stays on UDP 1900) |
| `data_dir` | `/data` or `~/.local/share/zilloscope-cast` | where the CID is kept (variable only) |

## Build and try

From the root of the repository:

```bash
(cd addon/cast && cargo test)             # 36 tests: packets, CID, settings, XML, SOAP, SSDP, events,
                                          # engine and real ffmpeg
(cd addon/cast && cargo build --release)  # build/rust/release/zilloscope-cast (≈ 1.1 MB)
```

ffmpeg and ffprobe must be on the `PATH`.

`still` sends a still picture until `--duration` (seconds) or Ctrl+C, then ends the stream. Without a file, a test
pattern: white border, red (top left), green (top right) and blue (bottom left) corners, hues from left to right. The
file is raw RGB of the display's size, which ffmpeg can make:

```bash
ffmpeg -i picture.png -vf scale=192:64 -frames:v 1 -f rawvideo -pix_fmt rgb24 picture.rgb
build/rust/release/zilloscope-cast still picture.rgb --target 127.0.0.1 --duration 10       # simulator
build/rust/release/zilloscope-cast still --target homeassistant.local --priority 150         # HA's relay
```

`play` reads a file or a URL as the renderer will: a video until its end, a GIF in a loop, a picture held, a cover
for the length of the audio; `--fit`, `--start` (seconds, video), `--duration`.

```bash
build/rust/release/zilloscope-cast play video.mp4 --target 127.0.0.1
build/rust/release/zilloscope-cast play http://camera/stream.m3u8 --target homeassistant.local --fit fill
build/rust/release/zilloscope-cast play aliens.gif --target 127.0.0.1 --duration 30
```

`serve` runs the renderer until Ctrl+C or SIGTERM; it appears on the network under the name `--name`:

```bash
build/rust/release/zilloscope-cast serve --target 127.0.0.1 --name Megazillo
```

`tests/dlna_dmr_check.py` tries it as HA's `dlna_dmr` integration does, with its library at the version HA pins:
SSDP discovery, subscriptions, then video (play, pause, seek while paused, resume, end), picture, sound with a cover
in the metadata, sound without a cover, volume; 27 checks.

```bash
python3 -m venv /tmp/upnp && /tmp/upnp/bin/pip install async-upnp-client==0.49.0
/tmp/upnp/bin/python addon/cast/tests/dlna_dmr_check.py      # renderer running alongside; exit code 0 if all pass
```

Exit codes: 0 normal end (Ctrl+C and SIGTERM included), 2 usage or settings, 3 unreadable file or media, 4 network,
5 ffmpeg missing or failing.
