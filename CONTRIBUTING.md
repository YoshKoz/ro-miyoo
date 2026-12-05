# Contributing

Automated contributors start with [AGENTS.md](AGENTS.md).

## Before you start

1. Fetch current remote status and work on your own branch or isolated worktree.
   Check issue ownership and active file/map claims before editing.
2. Keep `data.grf` local and unmodified. Asset changes are allowed under
   [AGENTS.md](AGENTS.md#asset-safety) and [docs/asset-workflow.md](docs/asset-workflow.md);
   large sets sync directly, while small approved files require the manifest and
   storage checks. Saves, credentials and build output remain protected.

## Checks before a pull request

```sh
bash build.sh test
CC=clang EXTRA_CFLAGS=-Werror bash build.sh test
bash tools/hostcheck.sh        # when SDL2, SDL2_ttf and SDL2_mixer are installed
bash build.sh content          # exit 77 means NOT RUN, not passed
bash build.sh ui
bash build.sh shops
```

Report only what actually ran. A test that did not run is **NOT RUN**, never "passed".

For the proposed work-package and communication taxonomy, see [docs/github-workflow.md](docs/github-workflow.md) (issue #285, pending maintainer review). A PR should identify its primary issue and contributed acceptance criteria, while an owner-approved direct commit records its commit SHA and tests on the issue. General questions belong in Discussions when available, not in stand-alone PRs.

## Delivery and integration

- Use a focused pull request when the owner requests one. A pull request is not
  mandatory for every task; controlled, non-forced direct integration is also
  allowed when the owner authorizes it.
- Keep unrelated edits out.
- Say which host and device checks ran, with the build identity.
- Record the source commit, asset-set ID before/after, files, checks and blockers.
- Update `CHANGELOG.md` with one factual entry for user-visible changes.

Yoshi's AI owns final integration to `main`. Never force-push or rewrite history.

## Style

The engine is C99 with no dynamic allocation in the game loop. Rendering is software, the memory budget is 48 MB,
and the target is 60 fps on the Miyoo Mini Plus. Generated scripts pass `shellcheck` (shell) or PSScriptAnalyzer
(PowerShell) before review.
