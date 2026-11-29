# RO Miyoo contributor guide

RO Miyoo is an offline C99 game for Miyoo Mini Plus and desktop systems. Read
[BUILD.md](BUILD.md) for build commands and [ARCHITECTURE.md](ARCHITECTURE.md)
before changing an unfamiliar subsystem. Follow more specific `AGENTS.md`
files in subdirectories when present.

## Project boundaries

- Keep gameplay offline and self-contained. Do not add a required server,
  account, or network service.
- Match the existing C99 code and 640 × 480 RGB565 software renderer.
- Keep memory and frame time suitable for Miyoo Mini Plus hardware. Avoid
  allocating memory during the game loop.
- Use authentic pre-renewal content where the project supports it. Do not add
  Renewal content or invent canonical Ragnarok Online characters, quests, or
  places. Check the roadmap and current issue for the feature's intended scope.
- Never add client files, extracted proprietary assets, converted client data,
  personal saves, credentials, or other private user data to Git or a release.
  Keep local test data outside version control and follow the release guard.

## Work process

- Inspect the current branch, worktree, relevant issue, and existing tests
  before editing. Preserve unrelated user changes.
- Make the smallest change that satisfies the requested outcome. Do not expand
  scope into unrelated roadmap work or refactors.
- For repository work, use a focused branch and pull request. Do not push to or
  merge into `main` unless the owner explicitly asks.
- Update `CHANGELOG.md` for user-visible features and fixes. Documentation-only
  changes do not need a changelog entry.
- Run checks appropriate to the change, following `BUILD.md`. Report exactly
  which checks ran and their results. Mark unavailable checks as **NOT RUN**;
  host checks do not establish device behavior. Do not claim physical-device
  results without testing on the device.
- Do not add tests unless requested or needed to demonstrate the behavior
  changed. When tests are run, prefer the narrowest relevant check, then run
  broader checks when the change warrants them.

## Reporting

Summarize what changed, what you verified, and any remaining dependency or
manual check. Use the language and format appropriate to the conversation.
Do not require a fixed greeting, fixed template, game-play claim, or artificial
"next task" when it does not apply.
