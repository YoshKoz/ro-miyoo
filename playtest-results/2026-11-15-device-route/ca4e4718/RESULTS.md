# Apparaatroute-run: eerste frame crasht op alle kandidaten — 2026-11-15

**Status: BLOCKED. Geen route-uitkomst.** De kandidaat sterft op het apparaat in het eerste frame, vóór de eerste
`perf`-regel, en wel op **elk** aanwezig binary — ook op twee oudere kandidaten die eerder wél 57 fps haalden. Dat
maakt dit een apparaat-/omgevingsdefect, geen regressie van de kandidaat. De route zelf is dus **niet** uitgevoerd:
geen PASS, geen verdict over winkelen of lopen.

Opdracht: eigenaar YoshKoz wees in de sessie van 2026-11-15 de Pi-agent aan als **exclusieve device-uitvoerder**
(`--executor-session pi-agent-2026-11-15-owner-appointed`). Uitgevoerd vanaf de laptop, SSH naar `miyoo`
(Miyoo Mini Plus, Onion, `MI`-SDL-backend). Dit dossier is de volledige, verse run; er is niets hergebruikt uit
eerdere rondes.

## Kandidaat (identiteit, geen aanname)

| Onderdeel | SHA-256 / waarde |
|---|---|
| App-map | `/mnt/SDCARD/App/ROMiyoo-dev` |
| `ro_miyoo` | `ca4e4718a7a0ba73d01e85256760c4332a10c98e6fe4f60efdd6bf30a7a31402` |
| `RO_VERSION` in het binary | `38f4bf6-dirty` (broncommit `38f4bf6`, werkmap was dirty bij bouwen: exacte diff **ONBEKEND**) |
| `rod` | `e6b95a3ef08da61d54a643d84490ec3f66890aa04dfa84a20f95d11984d6543d` |
| `keytap` | `7ab3e3ddd7009851c728c13ae58fc8320a9fc7935f01be2f26a8b0eef5ee987b` |
| Assets-manifest | `f21d5b408a08cd25bf84567ab1d8228d6dcd37fca24ff1209fcad47f1fe269a8` (alle bestanden onder `assets/`, per bestand gehasht; het manifest staat in `candidate.json` en is op het apparaat met `sha256sum -c` tegen de app-map gecontroleerd) |
| Helpers (`session.sh`, `run_camera.sh`, `shoprun.sh`, `route_run.sh`, `startup_run.sh`) | zie `candidate.json` |

De assets zijn identiek aan de conversie-output in deze repo: `prontera.rmap`
`26b1056a…`, `prt_in.rmap` `e81ce687…`, `npc_portal.rspr` `e0106696…` (lokaal en op het apparaat gelijk).

## Wat er is uitgevoerd

`python3 tools/devtest.py route --host miyoo --app /mnt/SDCARD/App/ROMiyoo-dev --package <kopie van de app>`
met de eigenaar-aanwijzing hierboven. De harness bouwt de route uit de warp-/NPC-metadata van het pakket
(`route-spec.json`), zet een disposable fixture-save klaar met de eigen `ro_save` (savetool) en neemt de device-lock
met het gedocumenteerde `session.sh`-protocol (MainUI `SIGSTOP`, lock-owner-token, alleen geregistreerde kinderen
worden gestopt).

| Case | Verdict | Detail |
|---|---|---|
| `preflight` | **PASS** | identiteit van binary, `rod`, `keytap`, helpers en alle assets vóór en na de case gelijk; geen game gestart |
| `full-route` | **FAIL** | het spel eindigde met `exit code: 139` (SIGSEGV) in het eerste frame; `rod` heeft daarom nooit kunnen attach-en |
| `route-reload` | **NOT RUN** | volgt uit de mislukte route; er is geen route-save om te herladen |

`full-route` had de checkpoints `start-town → entered-shop → bought-one → bought-two → returned-town` moeten lezen
(`route-spec.json`: prontera warp 3 cel (134,170) → prt_in, `near 126 123 1`, `tap 29`, 2× `tap 108`, 2× `tap 57`,
`tap 29`, prt_in warp 0 cel (135,128) → prontera).

## Eerste fout, en wat hem niét veroorzaakt

De game-log (`logs/route-case-game.log`) eindigt na `init done: VmRSS=13292 kB` en heeft géén
`startup frame upload=1 copy=1 present=1` en géén `first frame: present=1`. Het spel sterft dus in het eerste frame
(tekenen → upload → present), vóór het eerste `perf`-venster. Er is **geen core-dump en geen fault-address**: het
Onion-core-pad is `/etc/core.sh` → `/config/coredump.process_<pid>.gz`, en `/config` staat **100 % vol** (3,3 MB),
dus de dump kan niet worden geschreven.

Drie begrensde vervolgprobes op hetzelfde apparaat, elk met de lock-procedure, om de oorzaak in te perken:

| Probe | Variabele | Uitkomst |
|---|---|---|
| A | `ca4e4718`, `prt_in`, 12 s | `Segmentation fault`, `exit 139`, na `init done: VmRSS=13724 kB` |
| B | `ca4e4718`, `prontera`, 15 s | `Segmentation fault`, `exit 139`, na `init done: VmRSS=13252 kB` |
| C | `ca4e4718` met de **oude echte** `libEGL.so` (55 100 B, `ROMiyoo/lib`) vóór de inert stub uit deze package | `Segmentation fault`, `exit 139` — de EGL-stub van #62 is dus **niet** de oorzaak |
| D | oudere kandidaten `ROMiyoo` (`9ec0225e…`, `RO_VERSION a9e8591`) en `ROMiyoo-cand` (`023a19dc…`) | **beide** `Segmentation fault`, `exit 139` na `init done` |

Uitgesloten: het is niet kaart-specifiek (prt_in én prontera), niet de inert `libEGL.so` uit #62, en geen regressie van
`ca4e4718` — een ouder binary dat in de 91dbe9f-ronde nog 57 fps haalde, crasht nu op dezelfde plek.

Wat overblijft is de toestand van het apparaat zelf:

- `MemAvailable` 27 016 kB bij de start van de route-case en 29 464 kB bij de laatste probe; de werkende yaw-runs van
  13 november logden `MemAvailable=62176 kB` bij de start. Er is dus ~33 MB minder vrij geheugen dan in de ronde die
  wél frames presenteerde.
- `loadavg` 4,7 bij 85 taken, met onafgebroken kernel-spam `cfg80211_rtw_get_txpower` in `dmesg` (wifi-driver).
- `/config` 100 % vol, waardoor core-dumps onmogelijk zijn (zie boven).

## Wat expliciet niet is gedaan

- Geen reboot, geen power-cycle, geen `audioserver`-kill, geen brede `kill`, geen herstart van Onion: dat is
  eigenaarsbeslissing en de audioserver is een aparte gate.
- MainUI alleen met `SIGSTOP`/`SIGCONT` behandeld, zoals `session.sh` voorschrijft; na afloop draait MainUI weer
  (pid 1340) en er stonden geen `ro_miyoo`/`rod`/`keytap`-processen meer.
- Geen persoonlijke save aangeraakt: elke run had zijn eigen `--save-path` onder de case-map.
- Geen winkels (S01–S07) en geen yaw-matrix in deze ronde: die zijn in het 91dbe9f-dossier al op het apparaat gedaan
  en zijn niet opnieuw uitgevoerd.
- Geen frames, saves of proprietary assets in git; de probe-uitvoer hieronder is tekst.

## Wat er nodig is om verder te komen

1. **Eigenaar:** breng het apparaat terug naar de geheugen-/processtaat van 13 november (vrij geheugen ≥ ~60 MB) —
   dat betekent normaal een schone Onion-start. Zonder dat presenteert geen enkele kandidaat een frame.
2. **Eigenaar:** maak `/config` vrij (3,3 MB staat vol) zodat `/etc/core.sh` een core kan schrijven; dan is de crash
   met een fault-address te determineren in plaats van te vermoeden.
3. Daarna dezelfde `tools/devtest.py route` opnieuw, met dezelfde kandidaat-identiteit of een nieuwe ARM-build van
   `main` (`RO_VERSION` zonder `-dirty`).

Ruwe bewijzen in deze map: `logs/route-case-game.log` (spel-uitvoer, eindigt met `exit code: 139`),
`logs/route-case-status.txt` (lock/cleanup), `logs/route-case-ps-before.txt` / `ps-after.txt`,
`logs/route-case-stderr.txt` (helper-meldingen), `logs/route-case-results.json` (harness-verdict),
`candidate.json`, `route-spec.json`.
