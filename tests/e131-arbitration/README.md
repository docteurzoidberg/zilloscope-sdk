# E1.31 arbitration scenarios

Scenarios shared by the two versions of the source arbitration: the firmware's shared code
(`components/zilloscope/e131_arbiter.*`, device and simulator) and the relay (`addon/relay/src/arbiter.rs`). The rules
are those of ESPHome's `e131` component with `arbitrate_sources` (PR esphome/esphome#23329, merged on 2026-11-27 as
`573f036c`, `E131Component::arbitrate_()`), described at the top of `e131_arbiter.h`. Aligned on the version merged
on 2026-11-27 (bdraco's commits: runner-up timed from its last packet, kept after a handoff, source lost at exactly
2.5 s). Each version replays every `*.txt` file of this folder.

Format, one instruction per line (`#`: comment to the end of the line):

| Line | Meaning |
|---|---|
| `universes <first> <count>` | universes arbitrated (at the top of the file) |
| `source <name> <cid>` | a source and its CID (32 hexadecimal digits) |
| `packet <t_ms> <source> <priority> <universe> <sequence> [terminated] [preview] -> <apply\|take_over\|ignore>` | a packet received at `t_ms` and the expected decision |
| `shows <t_ms> <universe> <name\|none>` | the source shown by the universe at `t_ms` |
| `live <t_ms> <yes\|no>` | at least one universe has a source at `t_ms` |

Times never go back within a file, as on a device: before `live`, the runners call `expire`, as each step of the
device and each frame of the relay do; it forgets the sources silent for 2.5 s, so that one gone without its end
packet does not come back when the millisecond clock wraps (`clock_wraps.txt`).

Run the tests of the shared code, then the relay's:

```bash
python3 tools/run_tests.py
(cd addon && cargo test)
```

The relay also tells apart two cases the scenarios mark `ignore`: a packet from a source kept out (it forwards one
per second and per universe to the device) and an end packet of the source shown (it forwards it).
