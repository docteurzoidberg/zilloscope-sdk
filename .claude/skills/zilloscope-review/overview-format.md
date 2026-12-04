# Format of the overview (`plans/REVIEWS.md`)

Written in the user's language (every label below is translated into it), from the review files only. Code,
identifiers and paths quoted stay as written.

## Skeleton

```markdown
# Reviews of the repository: overview

Read-only reviews of the repository, asked for by the user on <YYYY-MM-DD>, one per domain, at commit `<hash>`.
Each has its file; this one links them, keeps their state and the recommended order of the corrections. None
changes the code: the corrections come afterwards, on request, one commit per lot. Previous reviews: archived in
`plans/history/reviews-<date>/` (<n> findings, <k> corrected) — or "none".

Made one after the other, in this order (the most useful first):

| # | Review | File | Scope | Prefix | State |
|---|---|---|---|---|---|
| 1 | Contracts between languages | `REVIEW-CONTRACTS.md` | formats written and read in C++, TypeScript, Rust, Python | CT | done: 20 findings (CT1 to CT20), 19 verified, 2 confirmed by a trial |
| 2 | … | … | … | … | … |

## Origin

<Why these reviews: the user's request, what happened before (a regression, the end of a fix plan, the previous
reviews and how far their corrections went).>

## Synthesis

<N> findings in all (CT 20, AD 19, …). High priority:

| Id | Finding |
|---|---|
| CT1 | <one line> |
| TL1, TL2 | <grouped when they share a cause> |

<Cross-domain themes seen in several reviews, in a few lines, with their ids.>

## Recommended order of the corrections

Lots across domains, each one commit, in this order: what breaks for the user now, then what is exposed on the
network, then the rest by part of the repository; improvements last.

1. **<Lot name>**: CT1, CT3, TL6. <Why together; what it needs: a firmware flash, a deployment to Home Assistant,
   the documentation in both languages.>
2. …

Lots that need a firmware compiled or flashed, or a deployment to Home Assistant, say so: those wait for the
user's decision.

## Progress of the corrections

Kept up to date at each fix commit; each finding corrected carries "corrected (`<commit>`)" in its review.

| Lot | Findings | Commit | Delivered to the device or Home Assistant |
|---|---|---|---|

Corrected: 0 findings out of <N>.
```

## Rules

- **State column**: "done: <n> findings (<first id> to <last id>), <v> verified, <t> confirmed by a trial". Later,
  while fixing: "; corrected: …" and "(… partly)".
- **Counts** come from the summary tables of the review files; check that each row has its section and the reverse.
  A grouped heading (`### TL4, TL5. …`) counts once for each of its ids. "Confirmed by a trial" counts the findings
  with a **Trial** bullet (the label translated), nothing else.
  Report any mismatch to the main session instead of fixing a review file.
- **High-priority table**: every finding whose priority is high or "high if confirmed", with "(to be verified)"
  when it is not `✓`.
- **Order of lots**: start from the "Proposed order" of each review, merge across domains (a fix that touches a
  shared format goes with the contracts), keep each lot small enough for one commit. Refactorings stay in lots of
  their own, never mixed with a fix, with their gain, risk and guard; placed after the fixes, except one that
  unblocks a fix (just before it).
- The progress table starts **empty**, with only its header row, and the count line at 0.
