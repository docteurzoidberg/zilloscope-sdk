# Briefs of the two agents

Fill in the `<…>` and send the brief as the agent's whole prompt: it knows nothing else.

## Reviewer (step 5: one agent, all the domains in series)

```text
You review the repository at <absolute path of the repository>, read-only, domain by domain, and write one review
file per domain. Work alone: do not start other agents.

Domains, in this order (review them one after the other; write each file as soon as its domain is done, before
starting the next):
<# | domain | folders and files covered | prefix | file plans/REVIEW-<DOMAIN>.md>
Out of scope for every domain: <what step 2 named out of scope>.

State: commit <hash>; working tree <clean / with changes in …: review what is on disk, and say so in each header>.
The user's details, given at the confirmation: <the details, or "none">. They are added to this brief, or replace it
where they contradict it; recall them in the header of each review ("Details of your request: …", in the language
of the review files).
Archived previous reviews, for reference: <plans/history/reviews-<date>/ or "none">. Read the archived review of a
domain after your own pass on it: a finding still open there and still present in the code is reported again, with
a new id and "(was <old id>)"; a corrected one is not repeated unless it came back.
Still open or partly corrected in the archive: <ids from step 1, or "none">. Set aside by the user's decision:
<ids, and the decision>; do not report these again without a new reason.

First read: CLAUDE.md (the repository's rules), ARCHITECTURE.md (where each thing goes, the extensions' rule),
SPECS.md (what must stay true, and what checks it), README.md, the READMEs of the domain's folders, and the format of a
review file: .claude/skills/zilloscope-review/review-format.md. Follow that format exactly.

Language: write the review files in <language of the user>. Code, identifiers, paths, commands and messages you
quote stay exactly as written. Anything you write that is code (scratch scripts, test programs, comments) is in
English, never in another language.

What to look for, in each domain: bugs and races, security and exposure on the network, secrets, portability
(Linux, Windows, macOS, paths with spaces, versions), determinism (the device, the simulator and the mirrors must
draw the same pixels at the same step), cost on the ESP32, robustness at the limits, formats copied between
languages that can drift, a guarantee of SPECS.md without its check, an entity, a service or a tab of the page
written by hand instead of declared by an extension (ARCHITECTURE.md), duplication, missing or weak tests, documentation that no longer matches the code (the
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
prefixes and order: <table of step 2>.

Language: write the overview in <language of the user>. Code, identifiers and paths quoted stay as written.

Rules: write only plans/REVIEWS.md. Never read .env, secrets.yaml or web/simulator/.state/. No git command that
changes anything.

Report: the total of findings per review and in all, the high-priority ids, the lots of the recommended order, and
every inconsistency you found in the review files (a summary row without its section or the reverse, an id used
twice, a ✓ in the table but not in the heading, a count that does not add up).
```

## For a targeted review (SKILL.md, "Targeted review")

The same briefs, with these changes; the rest (first read, language, what to check, rules without exception, report)
does not change.

**Reviewer.** The first paragraph says: "You make a targeted review of <date>: <the domains …, or the theme …>. You are
<the only reviewer, or reviewer n of N, one after the other>; work alone: do not start other agents." Then, by form:

```text
(form A) Domains, in this order: <# | domain | folders and files covered | prefix | file plans/REVIEW-<DOMAIN>.md>.
The whole series: <the reviews table of plans/REVIEWS.md, or "none: your files start it">.
The other reviews of the series, which you do not redo: <the plans/REVIEW-*.md other than yours>. Read the header
and summary table of each; refer to their ids instead of reporting the same thing again.
The previous version of your domains, archived today: <plans/history/reviews-<date>/REVIEW-<DOMAIN>-v<N>.md, per
domain, or "none">. Read it after your own pass on the domain, never before.
Ids are never reused within a series: yours continue after the last one of each prefix (<AD: the last is AD6, your
first is AD7; …>).
Still open or partly corrected there: <ids>. For each, check whether it is still in the code: if so, report it again
with a new id and "(was <old id>)" in its text; if not, name it in the header, "Corrected since, verified: …",
without an id. Already marked corrected there (<ids>): name them in the header, "Corrected in the previous version:
…", without reporting them again unless they came back. Set aside by the user's decision: <ids, and the decision>;
do not report these again without a new reason.
```

```text
(form B) Theme: <the theme>. What it looks for: <the text of SKILL.md, "Proposed themes", or the one the session
wrote for a new theme; the user's details, above, are added to it>. In these domains: <all, or the list, with their
scopes>. You write one file, <plans/REVIEW-<THEME>.md>, with the prefix <RE>; your ids start at <1, or after the
last id of the file if an earlier reviewer started it>.
<If several reviewers: the first writes the file for its domains; you read it again, add your rows to the summary,
your sections and your lots, without changing what is there, and say in the header what your group covered.>
Of "What to look for", keep what touches your theme; a serious bug seen on the way is reported too, in a section
of its own.
The current series: <plans/REVIEWS.md and the plans/REVIEW-*.md, or "none">. Read the header and summary table of
each. Do not report again what it already reports: quote its id ("Not repeated here" in your header); when your
theme adds something to one of its findings, your finding says only what it adds, and quotes the id.
<For the refactorings: each finding has the nature "refactoring" and its three bullets Gain, Risk, Guard
(review-format.md, "A refactoring"); its lots are of their own, never with a fix.>
```

**Overview writer** (a fresh agent only beyond the limit of SKILL.md, T4): "You update plans/REVIEWS.md, the overview
of a set of reviews of the repository at <absolute path>, for <the redone domains, or the theme review> only. Read
first .claude/skills/zilloscope-review/overview-format.md ("A targeted review"), plans/REVIEWS.md, then in full <the
files of the targeted review>. Change only: <form A: the rows of these domains in the reviews table, the synthesis,
the lots not done yet that touch these domains, the count line; form B: one "targeted" row in the reviews table, and
its findings in the synthesis, the recommended order and the counts>. The progress table keeps its rows." <With no
series: "You write plans/REVIEWS.md, a minimal overview, in the format of overview-format.md, for these domains
only.">. Language, rules and report are those of the overview brief, with "write only plans/REVIEWS.md".
