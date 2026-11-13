# Shop test tools (device S01–S07)

- `savetool.c` (host, links `engine/core.c` + `assets.c`): `make <shop|poor|full|field> <map.rmap> <out.dat>` writes a disposable fixture save through the game's own `ro_save`; `dump <save> <map.rmap>` prints zeny/HP/inventory. Fixtures: `fixtures/`.
- `keytap.c` (ARM, built with the Miyoo toolchain): presses Miyoo keys through `/dev/input/event0` (software input chain, not physical buttons).
- `shoprun.sh` (device): takes the device lock, copies the fixture to `shop/<name>.dat`, starts the candidate with `--save-path`, waits for load, injects the keys, quits with SELECT (saves), writes the log and `ps` snapshot.

Keys: B 29, A 57, UP 103, DOWN 108, RIGHT 106, SELECT 97. The fixture places the player next to the Tool Dealer (prt_in cell 126,123) with a named zeny/inventory; no value is patched during a transaction.
