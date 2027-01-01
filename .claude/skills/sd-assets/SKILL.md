---
name: sd-assets
description: Bring a zilloscope display's memory card (microSD) the packs of assets its firmware expects there (the pictures of the effects that say `assets: sd` in the YAML), over the network, with tools/sd_assets.py — what the display lacks, sent and read back, the packs of former versions removed on request — and put an effect's assets on the card or back in the flash. Load it after a firmware update of a display that has a memory card, after changing the pack (.zsp) of such an effect, with a new or an emptied card, for "the effect is unavailable", "file missing on the card", "fill the SD card", "put the assets on the SD", "the firmware is too large because of an effect's pictures".
---

# The effects' assets on the memory card

An effect with heavy pictures has a pack of assets, `<type>.zsp`. By default it is in the firmware's flash. With
`assets: sd` on its line, the firmware has only its name, its digest and its size, and the display reads it from its
card: another version of the pack is another file, which has to be brought to the card. **The card stays in the
display**: everything goes over the network.

## After a firmware update

```bash
python3 tools/sd_assets.py <address> --wait 60            # megazillo.local, an IP, localhost:<web_port> for a simulator
```

- It asks the display what it expects and lacks, sends that, and the display reads each file back before using it.
  Nothing lacking: nothing sent. The effect shown as unavailable starts by itself once its pack has come.
- `--wait`: the display restarts after an update, and its card comes in a few seconds after its page.
- `--dry-run` first when in doubt. **A display in service: ask the user before sending**, unless they just asked for it.
- The firmware has to run already: the former one expects the former packs. An effect whose pack changed is unavailable
  between its update and the sending; the others are not touched.
- Cut (Wi-Fi, a restart): run it again, it goes on from where it was.
- `--remove-old` removes the packs of former versions. Only when the user is happy with the new firmware: going back to
  the former one needs them (or sending them again from its version of the repository).

| It says | What to do |
|---|---|
| `no memory card in` | `--wait 30`; else the card is out, or was ejected from the display's page (it comes back at the next restart) |
| `version … is not on this machine` | the repository is not at the version the firmware was compiled from: go to it, or `--from` the `card/` folder of its build |
| `no memory card's files` | no `sd` capability in the firmware, or a core from before this: update it first |
| `damaged` | the display read back something else than what was sent: once more, then `--check`; then doubt the card |
| `no answer` | the address: an IP when `.local` does not resolve (WSL) |

`--check` has the display read again the packs it has, and replaces the damaged ones.

## Putting an effect's assets on the card, or back

1. The `sd` capability and PSRAM are in the display's hardware YAML (else the configuration is refused), and a card is in.
2. `- <type>: { name: …, assets: sd }` on **every** line of that type; without it, back in the flash.
3. Compile and flash, both only as the user allows; then the command above. The fingerprint does not change for it: where
   the bytes are is not in it.

An effect only shows once the pack is in the PSRAM, loaded whole; about 4 MB are loaded ahead, the others when their
effect is asked for. The pack itself: the `new-effect` skill. How it works: `ARCHITECTURE.md` ("Packs of assets").

## With a simulator

Its card is a folder (`web/simulator/.state/<project>/storage/sd`), out until the **Capabilities** card of its page puts it
in. The command is the same, on its `web_port`.

Nothing else of the card is read, moved or removed by the tool; never format a card.
