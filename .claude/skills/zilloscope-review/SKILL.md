---
name: zilloscope-review
description: Review the whole repository by domain, read-only — one review file per domain (`plans/REVIEW-<DOMAIN>.md`) and one overview (`plans/REVIEWS.md`) that also tracks the corrections; the previous reviews and their fix plan are archived first. Use it for "review the project by domain", "redo the reviews", "new code review of the repository", "a fresh review of every part". Also holds the convention for marking findings corrected while fixing.
---

# Review the repository by domain

The user asked for a new review of the repository, one file per domain. Run the steps below **in this order**,
from the repository's root. Speak with the user in their language; write the review files and the overview in that
language too (the one `CLAUDE.local.md` names for replies; if it names none, ask, or use English). Code,
identifiers, paths and commands quoted in them stay exactly as written.

```
1 state of the previous overview ─► 2 archive warning ─► 3 domains ─► 4 archive ─► 5 reviews (one agent, in series)
  ─► 6 overview (second agent) ─► 7 report
```

Rules for the whole skill, and for every agent it starts (repeat them in each brief):
- **Read-only.** No change to the code or to any tracked file; no `git add`, `git mv`, commit, stash, checkout or
  reset. The only files written are the review files and the overview in `plans/`, and the moves of step 4.
- **No firmware compiled nor flashed**, no deployment (card, modules, add-on), no request to Home Assistant that
  changes anything, nothing that announces itself on the network (mDNS, SSDP) or listens on the LAN.
- **Never read** `.env`, `secrets.yaml` or `web/simulator/.state/`; never print a secret (token, password, key).
- Code, identifiers, comments and scratch scripts in **English**, as `CLAUDE.md` requires.
- Questions to the user go through `AskUserQuestion` (load it with `ToolSearch` if it is deferred).

## 1. State of the previous overview

`plans/` is out of git (`.gitignore` has `/plans/`): open the files by their path, a repository search skips them.

```bash
ls plans/REVIEWS.md plans/REVIEW-*.md plans/PLAN-REVIEW-FIXES*.md 2>/dev/null
grep -nE '^### [A-Z]+[0-9]+[a-z]?(, [A-Z]+[0-9]+[a-z]?)*\. ' plans/REVIEW-*.md
```

If none of these exist, say there is no previous review and go to step 3.

Otherwise read `plans/REVIEWS.md` (its reviews table, its progress table, its "Corrected: N out of M" line) and
count, for each review file, from its finding headings (`### <PREFIX><n>. <title> …`, or a grouped heading
`### <PREFIX><n>, <PREFIX><m>. …` that counts once for each of its ids, its mark valid for all of them):
- **corrected**: the heading ends with ` — <word> (`<hash>`…)`, the word meaning *corrected* in the file's language;
- **partly**: same, the word meaning *partly*;
- **open**: no such suffix. `✓` alone only means *verified*, not corrected.
A review that keeps a tracking table of its own (an older form: Id, state) is counted from that table; a row
"partly, the rest set aside" (a decision of the user, written in the row) counts as closed, and is listed as such.

Check the marks while counting, and report what does not follow the convention below ("Keeping the overview up to
date while fixing") before going on:
- a heading with two marks (` — partly (…) — corrected`), or a mark without a commit hash: fix it to one mark, with
  every hash, in the review file (only the mark, nothing else), and say so;
- a heading with an id that is not a finding (a "verified without finding" item): not counted, and said;
- the overview's reviews table or its count line disagreeing with the headings: said, the headings win.

Report to the user: one line per review (file, findings, corrected, partly, open), then the progress table of the
overview as it stands. If any finding is open or partly corrected, ask: **abandon** (stop here, change nothing) or
**continue**. If everything is corrected, say so and continue.

Keep, for step 5's brief: the ids still open or partly corrected in the archive, and those set aside by a decision
of the user, with the decision (the reviewer would otherwise read the marks again, and could take a decision for an
open finding).

## 2. Warn about the archive

List the files that step 4 will move: `plans/REVIEWS.md`, every `plans/REVIEW-*.md`, and the fix plan made from
them if one exists (a `plans/PLAN-REVIEW-FIXES*.md`, or a plan the overview names as its order of corrections). Say
where they will go (step 4) and that nothing is deleted. Ask: **continue** or **cancel** (cancel = stop, change
nothing). Skip this step when there is nothing to archive.

## 3. Domains: proposed, then validated

- **Previous overview**: reuse its domains, their scopes and their finding prefixes, unless a prefix breaks the
  rule below (an older review gave one domain several one-letter prefixes, B, P, W, R, C, T, which start PR, WB,
  CT, TL): then propose one new prefix for that domain, say why, and let the user choose.
- **No overview**: derive them from the repository. Read `CLAUDE.md`, `README.md` and the READMEs of the top
  folders, and `git ls-files | cut -d/ -f1 | sort | uniq -c`. One domain per part with its own language or runtime
  (here, for instance: core components, display projects, web, add-on, tools), plus one cross-cutting domain for
  the formats written in one language and read in another (contracts). Every tracked top folder is either in a
  domain or named as out of scope. Prefixes: two capital letters, distinct, not the start of another prefix.
- **Skills and templates in git** (`.claude/skills/<name>/`, `.claude/setup/` and its templates) are reviewed as
  code: name them in the scope of a domain (the tools, here), not as part of a top folder seen in passing. Their
  commands, paths and script names must match the repository as it is; the templates must hold no fact of one
  installation; this skill is reviewed too.
- Order them: the most useful first (what can break for the user today), cross-cutting contracts early.

Show a table (#, domain, folders and files covered, prefix, review file `plans/REVIEW-<DOMAIN>.md` with the domain
in capitals) and ask the user to validate it, with an "Other" answer for changes. Apply the changes and show the
final table again only if it changed.

## 4. Archive

First check that `git check-ignore -q plans/REVIEWS.md` succeeds: if `plans/` is not ignored in this clone, stop
and ask the user before moving or writing anything there. Then:

```bash
date=<date of the reviews being archived: the overview's header, or the files' modification date>
dest=plans/history/reviews-$date        # then reviews-$date-2, -3 … if it exists
mkdir -p "$dest" && mv plans/REVIEWS.md plans/REVIEW-*.md <fix plan> "$dest"/
```

Plain `mv`, never `git mv` nor `git add`; nothing deleted.

## 5. Reviews: one background agent, in series

Note the state first: `git rev-parse --short HEAD` and `git status --short` (another session may be editing: the
reviews then describe the working tree, and say so).

Start **one** agent (`general-purpose`, in the background) with the reviewer brief of `briefs.md`, filled in. It
reviews the domains one after the other, in the order of step 3, and writes each `plans/REVIEW-<DOMAIN>.md` as
soon as that domain is done, in the format of `review-format.md`. One agent, not one per domain: the user's choice,
so that each review knows what the earlier ones already reported and refers to it instead of repeating it.

Wait for its notification; do not poll, do not review in parallel yourself. If it stops before the last domain
(context exhausted, error), keep the files written, tell the user, and start a new agent with the same brief for
the remaining domains only.

## 6. Overview: a second agent

When the reviews are written, start a **second, fresh agent** with the overview brief of `briefs.md`; it writes
`plans/REVIEWS.md` in the format of `overview-format.md`. A second agent rather than the reviewer, because:
- the reviewer's context is full after all the domains, and an overview written from memory drifts from the files;
- the overview must count and quote what the review files actually say: a fresh reader builds it from them, and
  catches what disagrees (a summary row without its section, an id twice, a count that does not add up), which it
  reports instead of fixing silently.

## 7. Report to the user

- The files written (`plans/REVIEW-*.md`, `plans/REVIEWS.md`) and the archive folder.
- Per review: findings, verified (`✓`), confirmed by a trial; the total.
- The high-priority findings (id and one line each), and the recommended order of correction lots.
- What the agents reported as inconsistent or not checkable (Windows, macOS, hardware, Home Assistant).
- If the local instructions keep an index of plans and studies (`CLAUDE.local.md`), update its review rows: the
  new files, the archive folder.

## Keeping the overview up to date while fixing

The convention of this repository, for any session that fixes findings (one commit per lot or step). Step 1 reads
exactly these marks, so keep them exact. After each fix commit:

1. **The review**: append to the finding's heading ` — corrected (`<hash>`)`, or ` — partly (`<hash>`: what was
   done; what remains)`, the word in the review's language. A later commit for the rest rewrites the whole mark
   as ` — corrected (`<first hash>`, `<last hash>`: what each did)`: one mark per heading, never a second one
   appended after the first. A grouped heading (`### TL4, TL5. …`) whose findings are not corrected together
   is split first into one heading per finding, each with its own mark. A finding confirmed or refuted on the way
   says so before the mark (e.g.
   ` — confirmed by a trial, corrected (`<hash>`)`).
2. **The overview** (`plans/REVIEWS.md`):
   - add or update the lot's row of the progress table (lot, findings, commit and documentation commit, delivered
     to the device or Home Assistant, or when it will be);
   - update the count line: "Corrected: N findings out of M (and X, Y partly)";
   - update the state column of the reviews table: "corrected: …", "(… partly)".
3. **The fix plan**, if one was written from the reviews: its tracking row for the step (state, commit,
   verification).

A finding is counted corrected only with its commit; a fix not yet delivered to a device or Home Assistant is
still corrected, and the progress table says when it will be delivered.
