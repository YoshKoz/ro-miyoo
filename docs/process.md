# How work is organised: continuous Kanban inside stage gates

**Verplicht vóór iedere taak:** lees de actuele [docs/SAMENWERKING.md](SAMENWERKING.md) op GitHub main. Die pagina bepaalt reserveringen, exclusieve bestandsgrenzen, één integrator voor gedeelde documentatie en de gezamenlijke afronding van PR #81/#82. Claim geen werk uitsluitend in een lokale branch.

This project runs a hybrid process on purpose: day-to-day work is a continuous pull queue, and the six milestones
are stage gates that only close on evidence. This page states that explicitly so a new agent does not re-derive it,
and so nobody mistakes a merged pull request for a passed gate.

There are no sprints, no story points and no velocity tracking, and that is a decision, not an omission (see
[Why no sprints](#why-no-sprints)).

## The two loops

| Aspect | Continuous loop (Kanban) | Stage-gate loop |
| --- | --- | --- |
| Unit | one `board/cards/<ID>-<slug>.md` card | one milestone `M0`..`M6` |
| State lives in | `BOARD.md` (rendered from the cards) + GitHub Milestone | issue/PR list + the milestone description |
| WIP limit | one card per agent (`AGENTS.md`: one agent, one branch) | one physical/device phase at a time |
| Moves when | the card's acceptance boxes are ticked with evidence | a dossier proves the stage's exit criterion |
| Closed by | `python3 tools/board.py finish <ID> --evidence <path>` then a merged PR | owner sign-off on the evidence, then the milestone is closed |
| Can a merge close it? | yes, with evidence | **no**: a merge or a review is never a test |

## Continuous loop (Kanban)

1. `python3 tools/board.py next` picks the highest-priority ready card.
2. `python3 tools/board.py claim <ID> --owner <name>` edits exactly one card, so two agents never collide.
3. Work happens on `agent/<name>/<task>` or a `fix/**`/`test/**`/`docs/**` branch in this repository, not a fork.
4. `python3 tools/board.py finish <ID> --evidence <path>` refuses an unticked acceptance box or a missing evidence
   path; the card moves to `review`.
5. The PR carries the card id and the evidence labels. Only the owner merges (`AGENTS.md`).
6. After the merge the card is `done`. `BOARD.md` is always regenerated, never hand-edited.

Columns are `ready → claimed → in review → done`, with `blocked` (waiting on an owner decision, device access or an
outside dependency) and `backlog` (agreed, not startable yet) beside them.

## Stage-gate loop

Each milestone in `.github` has a description with its exit criterion. A stage closes only when all four are true:

1. **One named candidate** — a commit (and for device work, a binary sha256) that the evidence refers to. Rebuilt
   from a clean tree, so the stamped version is the commit.
2. **A dossier** — `playtest-results/<date>-<stage>-<slug>/RESULTS.md` with the raw logs, JSON/CSV and hashes
   beside it. Label every result `host`, `device`, `NOT RUN` or `BLOCKED` with the reason.
3. **The gate's own refusal path** — host checks that can fail, not prose. Where a gate has no automated refusal
   (physical feel, listening, visual quality), an owner observation is the evidence and it is labelled as such.
4. **Owner sign-off** — required for anything physical or device-facing. AI measurement is never substituted for
   the owner's hand-play.

Only then is the GitHub Milestone closed. Milestones are also how stage state becomes queryable:
`gh api repos/YoshKoz/ro-miyoo/milestones` or the Milestones page.

## Why no sprints

- There is one owner and a few agents. Velocity measured over that population predicts nothing.
- The expensive part of the work is evidence, not implementation: a card is done when a dossier exists, and that
  is not estimable in points.
- The real risk is unreviewed device claims, which a time-boxed iteration does not catch. A stage gate does.
- The review checkpoint already exists at a finer grain: every PR runs `lint`, `host-tests` and
  `standalone-host`, and every device claim needs its own dossier.

If a cadence is ever wanted, add it as a card: a recurring planning/retro card is compatible with this process as
long as it does not turn into a second, competing task list. (Recurring monitoring was stopped at the owner's
request once already; do not restart it implicitly.)

## Where everything lives

| Question | Artifact |
| --- | --- |
| What am I allowed to pick up? | `BOARD.md` (generated), `board/cards/` (source of truth) |
| Can this be claimed? | `python3 tools/board.py next` |
| Is a stage open? | GitHub Milestones `M0`..`M6`, `docs/progress.md` |
| What is the exit criterion? | milestone description + `docs/physical-closeout.md`, `docs/integration-playtest.md` |
| What proves a claim? | `playtest-results/<date>-*/RESULTS.md` |
| Do I need the device? | `AGENTS.md` (one appointed executor, LAN only) + `docs/device-harness-hardening.md` |
| Why is this rule here? | this page, `AGENTS.md`, `AI_REVIEW.md`, `docs/archive/pull-requests.md` |
| What is still open on issue #31? | the issue itself plus card `DOC-015` |

## Not enforced by GitHub

This repository is private on a free plan, so **branch protection and required reviews are unavailable**
(`GET /branches/main/protection` returns 403). Consequence: nothing mechanically stops a push to `main` or a merge
without review. `main` is protected by convention in `AGENTS.md` and by the PR template's evidence checklist only.
Do not describe it as protected, and do not rely on an approval prompt that GitHub will never show.

Self-approval is also impossible: an owner reviewing their own PR gets `Review Can not approve your own pull
request`, so a review is recorded as a comment and the merge is the decision.
