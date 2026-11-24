# Contributing

Automated contributors start with [AGENTS.md](AGENTS.md).

## Before you start

1. Branch from `main` as `feat/...`, `fix/...`, `docs/...` or `test/...`. `main` takes changes through a pull
   request only.
2. Never commit Gravity's assets (`data.grf`, extracted sprites, maps, audio), a personal `save.dat`, or build
   output.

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

## Pull request

- One concern per pull request; keep unrelated edits out.
- Say which host and device checks ran, with the build identity.
- Update `CHANGELOG.md` with one factual entry.

## Style

The engine is C99 with no dynamic allocation in the game loop. Rendering is software, the memory budget is 48 MB,
and the target is 60 fps on the Miyoo Mini Plus. Generated scripts pass `shellcheck` (shell) or PSScriptAnalyzer
(PowerShell) before review.
