# Format of a review file (`plans/REVIEW-<DOMAIN>.md`, or `plans/REVIEW-<THEME>.md`)

One file per domain (or per theme, for a targeted review of form B), written in the user's language (every label below is translated into it). Code,
identifiers, paths, commands and messages quoted stay exactly as written. References are `path:line` at the
reviewed commit.

## Skeleton

```markdown
# Review of <domain> (`<main folders>`)      (a theme: "# Review of <theme>, across <domains>")

Review of <YYYY-MM-DD>, made read-only: **nothing is changed in the repository**. It covers <folders and files,
about N lines of <languages>>. Commit reviewed: `<hash>` (<"clean working tree", or "working tree with changes in
…">). <What it leaves to another review, and why.>

<What was run: the existing tests (results in numbers), throwaway trials outside the repository (what they showed),
`esphome config` if relevant. What was not contacted: Home Assistant, a device, the network. What could not be
tried: Windows, macOS, the hardware.> Findings marked ✓ were verified in the code or by a trial; "to be verified"
gives the degree of certainty.

Not repeated here: <ids of earlier reviews that cover the same thing, e.g. CT3 (…)>.

Previous version (<`plans/history/reviews-<date>/REVIEW-<DOMAIN>.md`; for a targeted review of form A,
`plans/history/reviews-<date>/REVIEW-<DOMAIN>-v<N>.md`>): reported again here <old ids → new ids>; corrected since,
verified: <old ids> <; form A: corrected in the previous version: <ids>>. <Or "none".>

Details of your request: <those the user gave at the confirmation, as the brief states them; the line is left out
when there are none>.

<A theme review only: its theme and what it looks for; its domains; the reviewers and what each covered, if several.>

## Inventory of <…>                  (optional, see below)

## Summary

| Id | Finding | Nature | Priority | Effort |
|---|---|---|---|---|
| XX1 ✓ | <one line: what goes wrong, where, for whom> | bug | high | small |
| XX2 | <…> (to be verified) | portability | medium | medium |

Verified without finding: <what was checked and found sound: secrets never printed, bounds respected, …>.
<Said here, or in a section without an id: an item that is not a finding never gets an id nor a `### <id>.`
heading, or step 1 of a later run would count it as an open finding.>

## 1. <Theme>

### XX1. <Short title> ✓

- **Where**: `path/file.ext:12-30` (<function>), `other/file:88`.
- **Mechanism** / **Scenario**: <what happens, step by step, in a concrete case the user could meet>.
- **Trial**: <only when one was made for this review: the throwaway test or the measurement, its command and its
  result. This bullet is what "confirmed by a trial" counts>.
- **Fix**: <the change proposed, precise enough to implement; the test that would have caught it>.

### XX2. <Short title> (to be verified, 70 % sure)

…

## Proposed order

1. **<Lot name>**: XX1, XX4, XX7. One commit.
2. …

## Out of scope

- <What was left out, and which review or plan covers it.>
- The content of `.env`, `secrets.yaml` and `web/simulator/.state/`: not read.
```

## Rules

- **Ids**: the prefix of the domain or the theme and a number, from 1, in the order of the summary table; never
  reused within a series. A targeted review of form A continues after the last number of its prefix (the previous
  version ended at AD6: the new one starts at AD7). A domain with several prefixes (one per theme) numbers each prefix
  on its own.
- **Summary table**: one row per finding, same order as the sections. Nature: bug, security, portability,
  determinism, embedded cost, robustness, latent drift, duplication, tests, tooling, config, cleanup, refactoring,
  spec ambiguity… Priority: high (breaks or exposes something for the user now), medium, low, or "high if confirmed".
  Effort: small, medium, large (or "small to medium").
- **A refactoring** (nature "refactoring": change the shape of the code without changing what it does) is proposed
  as a finding, with three more bullets after **Fix**:
  - **Gain**: what it brings, measured when possible (lines removed, a file going from 1 400 to 600 lines, logic
    that can finally be tested without the hardware or a running service, home-made code replaced by a library, and
    what that library costs: its size, its dependencies, its licence, its upkeep, its footprint on the ESP32);
  - **Risk**: what could change unseen (the pixels drawn on the device, the simulator or the mirrors, a timing, a
    wire format, a service name or an add-on option read elsewhere);
  - **Guard**: the test that proves nothing changes, existing or to be written first (a golden output, the same
    frames drawn before and after, a contract test).
  Its priority is low or medium, unless it unblocks a high-priority fix (say so). It never shares a lot with a fix:
  a "refactoring" lot of its own, which changes no behaviour.
- **Sections by theme** (bugs, security and secrets, tests, duplication, refactoring, …), numbered; findings inside them can
  come in any id order. Several close findings may share one heading (`### TL4, TL5. …`) only if they share a fix.
- **Each finding is checked**: verified by reading the code it names, or tried when a harmless local test can
  confirm it (an existing unit test, a script in a scratch folder outside the repository). Verified: `✓` after the
  title and after the id in the summary. Not verified: "(to be verified, N % sure)" in the title, and the reason in
  the text (depends on Home Assistant, Windows, the hardware…).
- **Confirmed by a trial**: a finding is, when it has a **Trial** bullet (a test run or a measurement made for this
  review, with its result); a trial cited elsewhere in the text does not count. The overview counts these bullets.
- **Where** names files and lines that exist at the reviewed commit; **Mechanism** or **Scenario** says how it
  happens, with numbers measured when there are some; **Fix** says what to change and which test to add.
- **Cross references**: a finding already reported by an earlier review of the same series is not repeated; name
  its id. A theme review quotes in the same way the findings of the series it overlaps, and says only what it adds.
  A finding still open in the archived review of the same domain (or in its previous version, form A), and still
  present, is reported again with its new id and "(was <old id>)" in its text; corrected since, it is named in the
  header, without an id.
- **Inventory table** (optional): when the domain is about something to enumerate, put the inventory before the
  summary. For cross-language contracts: | Contract | Source of truth | Copies | Detection today |, one row per
  format written in one language and read in another (protocol headers and codes, JSON payloads, packets, ABI of
  WebAssembly modules, add-on options, service names, constants copied by hand), "Detection today" saying which
  test, if any, would see the copies drift apart.
- **No correction marks** in a new review: they are added later, while fixing (see SKILL.md, "Keeping the overview
  up to date while fixing").
