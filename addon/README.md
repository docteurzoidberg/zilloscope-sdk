# Home Assistant add-on: Zilloscope Cast

Everything that runs in Home Assistant for the displays, in a single add-on for several displays (an add-on is
installed only once per Home Assistant). Taken from "Megazillo Cast" (folders `relay/`, `cast/`, `addon/` of
Megazillo's original repository) and generalised to several displays (the `displays` list, one range of universes
per display, one DLNA renderer per display: `zilloscope_cast/DOCS.md`).

| Folder | Content |
|---|---|
| `relay/` | Rust crate of the E1.31 relay: receives the senders, arbitrates the sources (sACN priority), forwards the winner to the display and serves the frames to the HA cards (WebSocket) |
| `common/` | Rust crate of what the two programs share, written once: the log, the options' values and a display's slug, E1.31 packets (the cast writes them, the relay reads them, a test has one read what the other writes), the HTTP server with its limits |
| `cast/` | Rust crate of the DLNA player: Home Assistant casts videos, pictures and cameras to it, read by ffmpeg and sent over E1.31 |
| `zilloscope_cast/` | **the add-on as Home Assistant reads it**: `config.yaml` (the list of displays: name, target, size, universes, ports), `Dockerfile`, `run.sh`, `DOCS.md`, `translations/`; `tools/build_addon.py` gathers it with the built binaries in `build/addon/zilloscope_cast/` |

The three crates form a Cargo workspace rooted in this folder (`Cargo.toml`, `Cargo.lock`): `cargo` commands run from
`addon/` or from a crate, and build into `build/rust/` at the root of the repository (`.cargo/config.toml`). Both
programs also run outside Home Assistant, in front of the simulator or of a display, with `pixel-cast`;
`ZS_OPTIONS_FILE` then gives them another options file than `/data/options.json`.

Only `build/addon/zilloscope_cast/` goes to Home Assistant (`tools/deploy_addon.py`): never the Rust sources.
