# E1.31 relay

E1.31 (sACN) proxy placed in front of the displays. The senders (the stream tool, xLights, agents) aim at the relay;
it forwards the packets to the device and serves the frames to the Home Assistant cards, which cannot receive UDP.
It runs in the Home Assistant add-on "Zilloscope Cast" (`../zilloscope_cast/`). Written in Rust (static binary,
rewritten on 2026-11-26 from a first TypeScript version, same settings and same output); it arbitrates the sources as
the device does.

```mermaid
flowchart LR
  SRC["senders"] -->|"E1.31, UDP 5568"| RELAY["relay"]
  RELAY -->|"E1.31 unicast"| DEV["device (or simulator)"]
  RELAY -->|"WebSocket /ws, frames"| CARD["HA cards (relay:)"]
```

- **Input**: UDP 5568, unicast, and multicast if the `multicast` option is on, for all the displays at once. Each
  display has its range of universes from its `universe` (170 pixels per universe: 73 universes for 192 × 64, 6 for
  35 × 25); the relay sorts the packets by display and ignores the others.
- **Arbitration**: universe by universe, a single source per display, with the device's rules (`src/arbiter.rs`,
  taken from the core's `components/zilloscope/e131_arbiter.h`): the highest priority wins, the lowest CID at equal
  priority; `Stream_Terminated` removes the source at once, and so do 2.5 s without a packet; when it leaves, the
  best source it kept out takes over (rules of ESPHome's merged `e131` component, `arbitrate_sources`);
  `Preview_Data` packets, priorities above 200 and out-of-sequence packets are ignored. Both versions replay the same
  scenarios (`tests/e131-arbitration/`).
- **Output to the device**: the packets of the source shown go on in unicast to the display's targets (`target`),
  renumbered from its `device_universe`, its end packets included (the device lets go at once too). Of the sources
  kept out, only one packet per second and per universe: the device thus knows the source that will take over and
  stays in stream mode during the handoff. The device does not need to join the multicast groups of its universes.
- **Output to the cards**: `ws://<host>:8771/ws/<display>` (its name in lower case; `/ws` alone: the first display),
  a raw RGB frame (width × height × 3 bytes) at each change, at most `max_fps` per second. A JSON message
  `{"t":"relay","name":…,"width":…,"height":…,"active":…}` (the card checks the size against its own) arrives on connection and at each start or end of a stream: the
  stream is active while a source is shown, or while a source kept out still sends. A card that sends
  `{"t":"frames","tagged":true}` (the card does from this version on) gets each frame after one byte that says what
  it is: 0 a frame of the stream, 1 the paint mode's drawing; the others get the frames alone, as before.
- **Paint mode in the cards**: a card that shows the paint mode on screen sends `{"t":"watch","paint":true}` (false
  when it stops: another mode, scrolled away, tab hidden). While at least one card of a display watches, the relay is
  a client of the device's web channel (`zilloscope_web`, the WebSocket of its page, found through
  `http://<web>/zilloscope/info`; `web`: the display's option, by default its first target's host, port 80): it asks
  for the canvas, again after the strokes of the other clients, at most 4 times per second, and sends it to the
  watching cards as raw RGB frames after `{"t":"paint","live":true}`. 2 s after the last card stops watching, it
  leaves the device, whose WebSocket places are few (4). When it cannot have the drawing, the watching cards are
  told why, `{"t":"paint","live":false,"problem":…}`, and the card shows it; a cause that lasts (the device and the
  add-on of different protocol versions, a device without the paint mode) is tried again after 3 s, then twice as
  long each time, up to once a minute; another (the device unreachable) every 3 s.
- **Gallery** (`gallery` option of a display): images kept for the device's web page, every browser alike.
  `GET /gallery/<display>` lists them (`{"width","height","images":[{"id","name","saved"}]}`, newest first),
  `POST /gallery/<display>?name=<name>` adds a PNG of the display's size (read from its IHDR; 512 KB at most, 500
  images and 50 MB per display), `GET` and `DELETE /gallery/<display>/<id>` read and remove one. CORS headers
  (private network access included) for the display's own page only: an origin whose host is the display's (`web`
  or target host, a target's address, the loopback); a `POST` or `DELETE` from another origin is refused (403), a
  client without an `Origin` is served. An unreadable `index.json` is set aside and rebuilt from the PNG files; PNG
  files it does not list are listed again. Stored in `/data/gallery/<display>/` (`ZS_GALLERY_DIR` for another folder): PNG files and an
  `index.json`.
- **Status**: `GET /status`: foreign packets (`ignored`: not E1.31, or outside the displays' universes); per display,
  packets shown (`packets`), forwarded (`forwarded`), kept out by the arbitration (`kept_out`), rates (packets in;
  `frames_per_second`: frames sent to the cards, 0 when none listens: a frame is copied only for them), sources (CID,
  address, name, priority, `shown`), targets (`send_failures`: packets that could not be sent to it; the log says
  when sends start failing and when the target is reached again), connected cards, paint (`watchers`, `live`, `problem`, `web`).
- **Bounds** (any machine of the network can send E1.31 or open a WebSocket):
  - sources: 64 remembered per display (the one heard longest ago is forgotten), forgotten after 60 s of silence;
    a new source is logged once a second at most, the others counted in the next line; a source kept out is
    forwarded once a second per universe, whatever its CID;
  - HTTP (`addon/common/src/http.rs`, shared with the cast): a request's headers within 10 s, 64 connections at once (the next
    ones wait);
  - cards: 16 per display (503 beyond), messages of 4 KB at most; pinged every 15 s and dropped after 45 s without
    a word (a tablet off the Wi-Fi), or when a frame takes more than 10 s to go out;
  - targets: resolved after the ports are open, each within 5 s, again every 5 s while one has no address (every
    60 s otherwise); a failure is logged once, until the target resolves again;
  - multicast: a warning tells the groups not joined (Linux allows 20 per socket by default,
    `net.ipv4.igmp_max_memberships`);
  - the arbitration's millisecond clock wraps after 49.7 days: each frame forgets the sources silent for 2.5 s
    (`Arbiter::expire`, as the firmware does at each step), so that one gone without its end packet stays gone.
- **Pixel placement**: the firmware's rules (`addon/common/src/e131.rs`, after the core's `components/zilloscope/e131.h`).

## With or without the relay

The relay is not needed to stream: the device receives E1.31 itself (its own receiver, UDP 5568, unicast, with the
same arbitration), and makes no difference between a packet from the relay and a packet from a source. The relay is
there to **show** the stream in the Home Assistant cards.

```figure
{strong:Without the relay}  (the card does not see the frames)

  E1.31 source ──UDP 5568──► {accent:Megazillo} (panels)
  HA card: screen "E1.31 STREAM / LIVE ON THE DEVICE"

{strong:With the relay}  (the card sees the stream)

  E1.31 source ──UDP──► {accent:relay} ──UDP 5568──► {accent:Megazillo}
                           │
                           └──WebSocket /ws──► HA card(s)
```

| | Without the relay | With the relay |
|---|---|---|
| Target of the source | the device's IP, port 5568 | the relay's IP, which forwards to the device (`target`) |
| Panels | stream shown | stream shown |
| HA card | "LIVE ON THE DEVICE" | the stream's frames |
| No source | "WAITING FOR SOURCE" everywhere | "WAITING FOR SOURCE" everywhere |

Either way, the device switches to stream mode by itself on the first frames, and goes back to the previous mode at
the end of the stream (`start_stream` holds the stream mode, `stop_stream` leaves it). Streaming straight to the
device:

```bash
cd web && npx tsx simulator/tools/stream.ts pattern plasma --host <megazillo-ip>
```

A third way, **multicast**: the source sends to the groups of the universes (`239.255.<hi>.<lo>`), and the device
as well as the relay (`multicast: true`) listen to them, without forwarding. The device uses unicast
(`method: unicast` in `projects/megazillo/esphome/devices/megazillo.yaml`): in multicast it would join 73 groups, to
be checked against the limit of the ESP32's network stack (lwIP).

## Settings

They come from `/data/options.json` (the add-on's options; `ZS_OPTIONS_FILE` for another file), then from the
`ZS_RELAY_<NAME>` environment variables. The displays are the `displays` list, described with its options in
`../zilloscope_cast/DOCS.md` (`name`, `target`, `width`, `height`, `universe`, `device_universe`). The other options
are shared:

| Option | Default | Role |
|---|---|---|
| `listen_port` | 5568 | UDP input port |
| `multicast` | false | also join the group of each universe |
| `ws_port` | 8771 | WebSocket and `/status` |
| `max_fps` | 30 | frames sent to the cards, at most |

Without `displays`, a single display named `display`, set by `targets`, `universe`, `width` and `height` at the top
level (defaults: no target, 1, 192, 64): the form of the tests and of the environment variables.

## Build and try

From the root of the repository:

```bash
(cd addon/relay && cargo test)             # decoding, placement, settings, arbitration (tests/e131-arbitration/)
(cd addon/relay && cargo build --release)  # build/rust/release/zilloscope-relay (≈ 0.9 MB)
```

Run the binary locally, in front of the simulator (which listens on the PC's port 5568), then send it a stream with
[pixel-cast](https://github.com/docteurzoidberg/pixel-cast):

```bash
ZS_RELAY_LISTEN_PORT=15568 ZS_RELAY_TARGETS=127.0.0.1:5568 build/rust/release/zilloscope-relay
pixel-cast --host 127.0.0.1 --port 15568 --size 192x64 --duration 10s pattern plasma
curl -s localhost:8771/status
```

## Home Assistant add-on

The relay runs in the "Zilloscope Cast" add-on (`../zilloscope_cast/`, `DOCS.md`), with the casting service: a static
binary built on the PC and gathered with the add-on in `build/addon/zilloscope_cast/` (`tools/build_addon.py`), copied
into HA's `/addons/` folder (`tools/deploy_addon.py`). Its options: `../zilloscope_cast/DOCS.md` (the `displays` list,
one range of universes and one target per display). Host network (`host_network`): UDP 5568 and the cards' port
(8771) are those of the HA host, without port mapping; multicast works if the option is on.

- **Card**: `relay: ws://homeassistant.local:8771/ws/<display>` (HA's address, the display's name in lower case). A HA
  page served over HTTPS refuses a `ws://` (mixed content): use the local HTTP address, or wait for an Ingress entry.
- **Log**: with `ZS_LOG_TAG=relay` (set by the add-on), each line carries `[relay]` after the time.
- The relay refuses to start if `/data/options.json` exists but cannot be read.
