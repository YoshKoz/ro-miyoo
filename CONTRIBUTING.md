# Contributing

**Verplicht vóór iedere taak:** lees de actuele [docs/SAMENWERKING.md](docs/SAMENWERKING.md) op GitHub main. Die pagina bepaalt reserveringen, exclusieve bestandsgrenzen, één integrator voor gedeelde documentatie en de gezamenlijke afronding van PR #81/#82. Claim geen werk uitsluitend in een lokale branch.

## Before you start

1. Read [docs/process.md](docs/process.md), then claim a card in `board/cards/` with
   `python3 tools/board.py claim <id>`.
2. Branch from `main` as `feat/...`, `fix/...`, `docs/...` or `test/...`. `main` takes changes through a pull
   request only.
3. Never commit Gravity's assets (`data.grf`, extracted sprites, maps, audio), a personal `save.dat`, or build
   output.

## Checks before a pull request

```sh
bash build.sh test
CC=clang EXTRA_CFLAGS=-Werror bash build.sh test
bash tools/hostcheck.sh        # when SDL2, SDL2_ttf and SDL2_mixer are installed
bash build.sh content          # exit 77 means NOT RUN, not passed
bash build.sh ui
bash build.sh shops
python3 tools/board.py check   # after touching a card
```

Report only what actually ran. A test that did not run is **NOT RUN**, never "passed".

## Pull request

- One card or one concern per pull request; keep unrelated edits out.
- Say which host and device checks ran, with the build identity.
- Update `CHANGELOG.md` with one factual entry, and the card through `tools/board.py finish`.
- Do not add `Closes #<n>` unless the card's own acceptance criteria are met.

## Style

The engine is C99 with no dynamic allocation in the game loop. Rendering is software, the memory budget is 48 MB,
and the target is 60 fps on the Miyoo Mini Plus. Generated scripts pass `shellcheck` (shell) or PSScriptAnalyzer
(PowerShell) before review.
