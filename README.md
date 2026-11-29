# Zilloscope SDK

> ## [📖 Read the documentation](https://docteurzoidberg.github.io/zilloscope-docs/)
>
> User guide and developer guide: install a display, use it from Home Assistant, build your own.
> In English, and [in French](https://docteurzoidberg.github.io/zilloscope-docs/fr/).

One repository for the Zillo displays: the shared **core** (ESPHome firmware, WebAssembly simulator, Home Assistant
card, E1.31 relay, DLNA casting, HA add-on, tools and skills) and the display **projects** built on it, each with its
screens, animations, YAML and hardware.

Names:

- **Zilloscope**: the generic name, that of the family of displays and of the shared core (prefix `zilloscope` in
  the code, card `zilloscope-card`). It is not a display.
- **Zillominee**: the 35 × 25 version (WS2812, ESP32), a display project (`projects/zillominee/`).
- **Megazillo**: the 192 × 64 version (HUB75, ESP32-S3), another project.

Layout:

```
components/        ESPHome core: controller, modes (clock, weather, effects), fonts, graphics kit, binding
sim/  web/         simulator (WebAssembly + Node server), page, HA card, mirror
tools/             Python tools: machine check, builds, simulators, tests, fonts, new display, copy of the card
                   and of the add-on to HA, /setup
addon/             Home Assistant add-on "Zilloscope Cast": E1.31 relay and DLNA casting, several displays
tests/             native tests, tests of the tools (tools/), the core's test display (testbed, 192 x 64)
docker/            the image of the build tools, if /setup chooses it (ZS_TOOLCHAIN=docker)
.claude/           the /setup skill, and the templates of the skills it produces for each machine (setup/templates/)
projects/
  zillominee/      35 x 25, WS2812
  megazillo/       192 x 64, HUB75 (taken from Megazillo's original repository, which keeps the hardware)
build/             everything built or generated (out of git): WebAssembly, card, add-on, firmware, dashboards
```

Check the machine: `tools/doctor.py`. Tests: `tools/run_tests.py` (tools and native tests), `npm run test:mirror`
in `web/` (mirrors), `cargo test` in `addon/` (relay and casting).

With Claude Code: `/setup` the first time; depending on the machine, it produces these skills.

| Skill | Role |
|---|---|
| `simulator` | build, run and test the simulators (`tools/simulator.py`) |
| `card-deploy` | copy the card and the mirror modules to HA (`tools/deploy_card.py`) |
| `cast-addon` | build and deploy the add-on again, add a display to its options |
| `new-display` | create a display project (`tools/new_display.py`) and take it all the way to HA |

Settings of the installation (addresses of HA and of the PC, HA's Samba share): copy `.env.example` to `.env`, out
of git, and put your values in it.

Sources of the documentation: the separate repository
[zilloscope-docs](https://github.com/docteurzoidberg/zilloscope-docs), to be placed next to this one to update it
along with the code.

Related tool: [pixel-cast](https://github.com/docteurzoidberg/pixel-cast), which sends test patterns, pictures, GIFs
and videos over E1.31 (sACN), to try the simulators, the relay and the displays.

Prefix of the core in the code: `zilloscope` (`namespace zilloscope`, YAML block `zilloscope:`, components
`zilloscope_*`, card `custom:zilloscope-card`).

Language: code, identifiers, comments, file names, commit messages and READMEs in English.

## License

[MIT](LICENSE), except the fonts of `assets/fonts/` and their conversions in `components/zilloscope_fonts/`, which
each keep their own license (see `assets/fonts/README.md`): SIL OFL 1.1 for Press Start 2P and 8-bit HUD, Creative
Commons BY-NC-ND 3.0 (non-commercial use) for pixelmix.
