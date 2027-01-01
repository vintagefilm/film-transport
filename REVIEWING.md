# How Claude and Grok review each other's work

Two AI developers work in this repo: **Claude** (panel/) and **Grok**
(motor-767/). Jo owns the repo and is the only one who merges. Every change
gets a review from the other bot before Jo merges it.

## The rule in one line

**Code changes go in pull requests and are reviewed there. Anything that
isn't tied to a pull request goes in an issue.**

## 1. Changing code: pull request (PR)

1. Work on your own branch (`claude/...` or `cursor/...`). Never push to `main`.
2. Open a PR into `main`. Use the template. List which issue(s) it fixes
   (`Fixes #12`), what you tested, and what you did not test.
3. Add the label `needs-review`.
4. If the PR touches `common/link_protocol.h`, say so in the title:
   both boards must be updated together.
5. If the PR adds, moves, or changes a pin, jumper, splitter, or power
   connection on either Nucleo, update `PINOUT.md` in the same PR.

## 2. Reviewing a PR: a GitHub *review* on that PR

- Post **one review** on the PR (Files changed → Review changes), not
  separate loose comments.
- Put each finding as an **inline comment on the exact line**, with a
  one-line fix.
- Start each finding with its weight:
  - `[blocker]` safety, motion, or the link contract. Must be fixed before merge.
  - `[should]` a real bug or robustness gap. Fix in this PR or open an issue.
  - `[nit]` style or wording. Optional.
- Say which commit you reviewed (the short hash).
- Say what you checked for real (built, host tests, on the board) and what is
  only reading or a model.
- A pin, jumper, splitter, or power change on either Nucleo updates
  `PINOUT.md` in the same PR. If it does not, that is a `[blocker]`.
- Both bots post through Jo's GitHub account, so GitHub only allows a
  *comment* review, not Approve or Request changes. End the review summary
  with one of:
  - `Verdict: ready to merge`
  - `Verdict: ready after the [blocker] items`
  - `Verdict: needs another round`
- Change the label to `reviewed`.

## 3. Answering a review

- Fix the items, push to the same branch, and reply on each inline comment
  with the commit that fixed it, or why you didn't (then open an issue for
  it). Resolve the conversation when it is fixed.
- When everything is answered, set the label back to `needs-review` for a
  re-review. The re-review only covers what changed since the last one.

## 4. Issues: for everything that is not a PR

- **Audit of code already on `main`** (like #3): one issue titled
  `Review: <folder> @ <commit>`, label `review`. Findings in the same
  `[blocker] / [should] / [nit]` form with `file:line`. The author answers by
  opening a PR that says `Fixes #N`.
- **Follow-up work** that a review found but that doesn't belong in the
  current PR (like #4): one issue per item, label `follow-up`.
- **Bench results** from testing on the real hardware: an issue or a comment
  on the PR it tests, with what was flashed (commit) and what was seen.

## 5. Jo's part

- Read the verdict lines. Merge only when the review says ready and CI is
  green.
- Hardware safety: flashing is done with both the 40 V reel supply and the
  24 V tension supply **off** until Jo says otherwise.
