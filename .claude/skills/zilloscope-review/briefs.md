# Briefs of the two agents

Fill in the `<…>` and send the brief as the agent's whole prompt: it knows nothing else.

## Reviewer (step 5: one agent, all the domains in series)

```text
You review the repository at <absolute path of the repository>, read-only, domain by domain, and write one review
file per domain. Work alone: do not start other agents.

Domains, in this order (review them one after the other; write each file as soon as its domain is done, before
starting the next):
<# | domain | folders and files covered | prefix | file plans/REVIEW-<DOMAIN>.md>
Out of scope for every domain: <what step 3 named out of scope>.

State: commit <hash>; working tree <clean / with changes in …: review what is on disk, and say so in each header>.
Archived previous reviews, for reference: <plans/history/reviews-<date>/ or "none">. Read the archived review of a
domain after your own pass on it: a finding still open there and still present in the code is reported again, with
a new id and "(was <old id>)"; a corrected one is not repeated unless it came back.
Still open or partly corrected in the archive: <ids from step 1, or "none">. Set aside by the user's decision:
<ids, and the decision>; do not report these again without a new reason.

First read: CLAUDE.md (the repository's rules), README.md, the READMEs of the domain's folders, and the format of a
review file: .claude/skills/zilloscope-review/review-format.md. Follow that format exactly.

Language: write the review files in <language of the user>. Code, identifiers, paths, commands and messages you
quote stay exactly as written. Anything you write that is code (scratch scripts, test programs, comments) is in
English, never in another language.

What to look for, in each domain: bugs and races, security and exposure on the network, secrets, portability
(Linux, Windows, macOS, paths with spaces, versions), determinism (the device, the simulator and the mirrors must
draw the same pixels at the same step), cost on the ESP32, robustness at the limits, formats copied between
languages that can drift, duplication, missing or weak tests, documentation that no longer matches the code (the
documentation repository `../zilloscope-docs`, if it exists, read-only), cleanup; and the refactorings worth their
price: a file too large, responsibilities mixed in one module, a missing abstraction (or one too many), dead code,
home-made code a library would replace. Each one states its gain, its risk and the test that guarantees it changes
nothing (review-format.md, "A refactoring"); propose one only when the gain is clear, never for taste.

Check every finding: verify it by reading the code it names, or try it when a harmless local test can confirm it
(an existing unit test, `python3 tools/run_tests.py`, a throwaway program or script in a scratch folder outside the
repository). Mark it ✓ when verified; otherwise write "(to be verified, N % sure)" and why. Measure when you can.

Rules, without exception:
- Read-only: change no file of the repository except the review files you write in plans/; no git add, git mv,
  commit, stash, checkout or reset. Scratch work goes outside the repository. The existing tests may write into
  build/ (ignored by git).
- Never compile nor flash a firmware (`esphome compile`, `run`, `upload`); `tools/toolchain.py run esphome config
  <yaml>` (validation only, without --show-secrets) is allowed.
- No deployment (card, modules, add-on), no request to Home Assistant that changes anything, no simulator or
  service started that listens on the LAN or announces itself (mDNS, SSDP); a server needed by a trial binds to
  127.0.0.1 or runs in an isolated network namespace.
- Never read .env, secrets.yaml or web/simulator/.state/; never print a secret (token, password, key). If a tool's
  output shows one, do not copy it into a file and say so in your report.

Each review refers to the earlier reviews of this series for what they already reported, instead of repeating it.

When all the files are written, report: per file, the number of findings, verified, confirmed by a trial; the
high-priority ones (id, one line); what you could not check; any secret seen by accident.
```

## Overview writer (step 6: a second, fresh agent)

```text
You write the overview of a set of read-only reviews of the repository at <absolute path of the repository>:
plans/REVIEWS.md. Read first the format: .claude/skills/zilloscope-review/overview-format.md, and follow it
exactly. Then read every review file in full: <list of plans/REVIEW-*.md, in the order of the domains>. Work only
from these files; do not review the code again and do not change any review file.

Facts for the header and the origin: date <YYYY-MM-DD>; commit <hash>; the user's request: <one or two lines>;
previous reviews: <archive folder, their findings and how many were corrected, or "none">; domains, scopes,
prefixes and order: <table of step 3>.

Language: write the overview in <language of the user>. Code, identifiers and paths quoted stay as written.

Rules: write only plans/REVIEWS.md. Never read .env, secrets.yaml or web/simulator/.state/. No git command that
changes anything.

Report: the total of findings per review and in all, the high-priority ids, the lots of the recommended order, and
every inconsistency you found in the review files (a summary row without its section or the reverse, an id used
twice, a ✓ in the table but not in the heading, a count that does not add up).
```
