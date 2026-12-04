"""Render docs/media/progress.svg: whole-game progress of the single-player pre-renewal port.

usage: progress_card.py <repo> <skill_tree.yml> <out.svg> <sha> <date> [out-detail.svg]
The first output is the short card on the README. When a sixth path is given, the same numbers are
drawn a second time with every detail section (gates, ladders, lanes, per-map counts, PR ledger).
skill_tree.yml is rAthena db/pre-re/skill_tree.yml at the commit in catalog/world.json;
skill_db.yml is read next to it. The staged map list is read from tools/ro_assets.sh, so the
card cannot drift from the asset pipeline. catalog/pr-ledger.json is a committed snapshot of the
closed pull requests (regenerate with the command recorded in the file). No client data is
needed or embedded.
"""
import json
import re
import sys
from html import escape
from pathlib import Path

repo, tree_path, out, sha, date = sys.argv[1:6]
out_detail = sys.argv[6] if len(sys.argv) > 6 else None
repo = Path(repo)

GREEN, YELLOW, RED, EMPTY = "#5aa845", "#d8a72c", "#d9534f", "#2a2d35"
BG, FG, DIM, LINE = "#17181c", "#e6e8ec", "#8f95a0", "#2e3138"
SANS = "Inter, 'Segoe UI', system-ui, -apple-system, Helvetica, Arial, sans-serif"
MONO = "'JetBrains Mono', 'SFMono-Regular', Consolas, 'Liberation Mono', monospace"
W, PAD = 1340, 26

world = json.loads((repo / "catalog/world.json").read_text(encoding="utf-8"))
model = json.loads((repo / "catalog/progress-model.json").read_text(encoding="utf-8"))
rathena = world["reference"]["rathena_commit"][:7]
MULTI = re.compile(r"_cas\d+$|^nguild_|^pvp_|^gld_dun|^arena_room$|^prt_are_in$|^n_castle$")
maps = {k: v for k, v in world["maps"].items() if v["status"] == "content" and not MULTI.search(k)}
# One source of truth for the staged set: the asset script's default_maps array.
staged = re.search(r"^default_maps=\(([^)]*)\)", (repo / "tools/ro_assets.sh").read_text(encoding="utf-8"), re.M)
if not staged:
    raise SystemExit("progress_card: default_maps not found in tools/ro_assets.sh")
SLICE = staged.group(1).split()
sl = [maps[k] for k in SLICE]
next_ring = sorted({w[2] for m in sl for w in m["warps_out"]} & maps.keys() - set(SLICE))

def total(f, ms): return sum(f(m) for m in ms)
species_all = {s[0] for m in maps.values() for s in m["spawns"]}
species_sl = {s[0] for m in sl for s in m["spawns"]}

jobs_defined = len(re.findall(r"\{\s*RO_JOB_\w+,\s*\"", (repo / "engine/ro_jobs.c").read_text(encoding="utf-8")))

# Every pre-renewal class a single player can reach; rebirth Novice/first jobs, mount variants,
# Baby classes (adoption needs two players) and unused classes are left out.
JOBS = ["Novice", "Swordman", "Mage", "Archer", "Acolyte", "Merchant", "Thief", "Knight", "Priest", "Wizard",
        "Blacksmith", "Hunter", "Assassin", "Crusader", "Monk", "Sage", "Rogue", "Alchemist", "Bard", "Dancer",
        "Supernovice", "Gunslinger", "Ninja", "Lord_Knight", "High_Priest", "High_Wizard", "Whitesmith", "Sniper",
        "Assassin_Cross", "Paladin", "Champion", "Professor", "Stalker", "Creator", "Clown", "Gypsy", "Taekwon",
        "Star_Gladiator", "Soul_Linker"]
tree, job = {}, None
lines = Path(tree_path).read_text(encoding="utf-8").splitlines()
for i, ln in enumerate(lines):
    if m := re.match(r"  - Job: (\w+)", ln):
        job = m.group(1)
        tree.setdefault(job, [])
    elif job and (m := re.match(r"      - Name: (\w+)", ln)):
        nxt = lines[i + 2] if i + 2 < len(lines) else ""
        if not m.group(1).startswith("WE_") and "Exclude: true" not in nxt:
            tree[job].append(m.group(1))
skills = {s for j in JOBS for s in tree[j]}

# skill_db.yml says which tree entries are active (they have a TargetType) and which are passive.
# Counting active skills only is like for like with the engine, which implements active skills.
db = Path(tree_path).with_name("skill_db.yml").read_text(encoding="utf-8", errors="replace")
has_target, entry = {}, None
for ln in db.splitlines():
    if re.match(r"  - Id: ", ln):
        entry = None
    elif m := re.match(r"    Name: (\w+)", ln):
        entry = m.group(1)
        has_target[entry] = False
    elif entry and ln.startswith("    TargetType:"):
        has_target[entry] = True
active_skills = {s for s in skills if has_target.get(s)}
implemented = [s for s in re.findall(r"^    RO_SKILL_([A-Z_0-9]+),",
                                     (repo / "engine/core.h").read_text(encoding="utf-8"), re.M)
               if s not in ("AUTO", "COUNT")]

# NPC commands actually referenced by the 25-map slice's compiled .rnpc files.
cmd_block = (repo / "engine/npcvm.c").read_text(encoding="utf-8")
cmd_block = cmd_block[cmd_block.index("CMD_NAMES[C_COUNT] = {"):]
cmd_block = cmd_block[:cmd_block.index("};")]
vm_commands = set(re.findall(r'"([a-z_0-9]+)"', cmd_block))
vm_used = set(model["commands"])
vm_covered = vm_used & vm_commands

def has_marker(rel, marker):
    return marker in (repo / rel).read_text(encoding="utf-8", errors="replace")

service_rows = model["service_chains"]
service_done = [r for r in service_rows if has_marker(r["file"], r["marker"])]
system_rows = model["item_systems"]
system_done = [r for r in system_rows if has_marker(r["file"], r["marker"])]
real_suite = has_marker("engine/test_quests.c", "run_real_quests")
save_v11 = int(re.search(r"^#define RO_SAVE_VERSION (\d+)", (repo / "engine/core.h").read_text(encoding="utf-8"), re.M).group(1)) >= 11
asset_state = json.loads((repo / "config/assets.lock.json").read_text(encoding="utf-8")).get("status", "BLOCKED")
asset_lock = json.loads((repo / "config/assets.lock.json").read_text(encoding="utf-8"))
ledger_path = repo / "catalog/pr-ledger.json"
ledger = json.loads(ledger_path.read_text(encoding="utf-8")) if ledger_path.exists() else None

def row(label, num, den):
    return dict(label=label, num=num, den=den, pct=100 * num / den)

world_rows = [
    row("Single-player maps playable", len(SLICE), len(maps)),
    row("Catalogue warps on those maps", total(lambda m: len(m["warps_out"]), sl), total(lambda m: len(m["warps_out"]), maps.values())),
    row("Catalogue shops on those maps", total(lambda m: len(m["shops"]), sl), total(lambda m: len(m["shops"]), maps.values())),
    row("Monster species spawning there", len(species_sl), len(species_all)),
    row("Monster spawn lines there", total(lambda m: len(m["spawns"]), sl), total(lambda m: len(m["spawns"]), maps.values())),
    row("Catalogue NPCs on those maps", total(lambda m: sum(m["npcs"].values()), sl), total(lambda m: sum(m["npcs"].values()), maps.values())),
    row("Catalogue quests on those maps", total(lambda m: m["quests"], sl), total(lambda m: m["quests"], maps.values())),
]
job_rows = [
    row("Job classes defined and changeable", jobs_defined, len(JOBS)),
    row("Active class skills implemented", len(implemented), len(active_skills)),
]
engine_rows = job_rows + [
    row("NPC commands used by the 25-map slice", len(vm_covered), len(vm_used)),
    row("Service chains with host coverage", len(service_done), len(service_rows)),
    row("Item/system groups with host coverage", len(system_done), len(system_rows)),
    row("Co-op ladder (C1-C3)", 1, 3),
]
avg = lambda rs: sum(r["pct"] for r in rs) / len(rs)
world_pct, job_pct = avg(world_rows), avg(job_rows)
engine_pct = avg(engine_rows)
overall = (world_pct + engine_pct) / 2

# Whole-game milestones (ROADMAP.md). Status only; the percentage comes from the measured rows.
WHOLE = [("W1", "data pipeline", "met"), ("W2", "world budget", "open"), ("W3", "all maps", "blocked"),
         ("W4", "monsters", "partly"), ("W5", "NPC scripts", "partly"), ("W6", "quests", "partly"),
         ("W7", "jobs + skills", "partly"), ("W8", "items + systems", "partly"), ("W9", "full release", "open")]
GATES = [
    ("A1", "accepted asset set", "blocked" if asset_state == "BLOCKED" else "met"),
    ("A2", "real-asset service suite", "met" if real_suite else "open"),
    ("S1", "save v11 migration", "met" if save_v11 else "open"),
    ("D1", "device world budget", "open"),
    ("C3", "two-device co-op", "open"),
    ("R1", "release", "open"),
]
FIRST = [("P1", "convert data.grf", "met"), ("P2", "catalogue", "met"), ("P3", "RAM / load", "open"),
         ("P4", "region gate", "partly"), ("P5", "release guard", "met"), ("N1", "combat reads", "partly"),
         ("N2", "job art", "blocked"), ("N3", "early route", "met"), ("N4", "1st release", "open")]
COOP = [("C1", "lockstep core", "met"), ("C2", "host / join", "open"), ("C3", "two devices", "open")]

el = []
def t(x, y, s, size=17.0, fill=FG, weight=400, anchor="start", font=SANS):
    el.append(f'<text x="{x}" y="{y}" font-family="{font}" font-size="{size}" fill="{fill}" font-weight="{weight}" '
              f'text-anchor="{anchor}">{s}</text>')
def r(x, y, w, h, fill):
    el.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}"/>')
def segbar(x, y, pct, nseg=40, sw=11, gap=2, h=11):
    n = round(pct * nseg / 100)
    if pct > 0: n = max(n, 1)
    if pct < 100: n = min(n, nseg - 1)
    for i in range(nseg):
        r(x + i * (sw + gap), y, sw, h, (GREEN if pct >= 100 else YELLOW) if i < n else EMPTY)
def fmtn(n): return f"{n:,}"
def section(y, title, right=""):
    t(PAD, y, escape(title), 22, FG, 600)
    t(W - PAD, y, right, 21, FG, 700, "end")
    r(PAD, y + 14, W - 2 * PAD, 1, LINE)
    return y + 48
def rows(y, rs):
    for rr in rs:
        t(PAD, y, escape(rr["label"]), 18)
        segbar(466, y - 12, rr["pct"])
        t(W - PAD, y, f'{rr["pct"]:.2f}% {fmtn(rr["num"])}/{fmtn(rr["den"])}', 15, FG, 400, "end", MONO)
        y += 28.5
    return y
def tiles(y, items, cols=9):
    tw, tg = (W - 2 * PAD - (cols - 1) * 6) / cols, 6
    for i, (k, name, st) in enumerate(items):
        x = PAD + i * (tw + tg)
        fill = {"met": GREEN, "partly": YELLOW, "blocked": RED}.get(st, EMPTY)
        ink = "#1b1d21" if fill != EMPTY else FG
        r(x, y - 12, tw, 68, fill)
        t(x + 12, y + 10, k, 16, ink, 700, font=MONO)
        t(x + 12, y + 34, escape(name), 15, ink if fill != EMPTY else DIM)
        t(x + tw - 10, y + 10, st, 14, ink, 600, "end")
    return y + 84

def para(y, s, size=16.0, fill=DIM, x=PAD, lh=21.0):
    """Wrap one paragraph inside the card width and return the next baseline."""
    maxc = max(20, int((W - PAD - x) / (size * 0.53)))
    line = ""
    for w in str(s).split():
        cand = (line + " " + w).strip()
        if len(cand) > maxc and line:
            t(x, y, escape(line), size, fill)
            y += lh
            line = w
        else:
            line = cand
    if line:
        t(x, y, escape(line), size, fill)
        y += lh
    return y

def cut(s, n):
    s = str(s)
    return s if len(s) <= n else s[:n - 3] + "..."

def detail(y, code, status, text, size=16.0):
    """Status dot + code + status word + wrapped explanation."""
    fill = {"met": GREEN, "partly": YELLOW, "blocked": RED}.get(status, EMPTY)
    r(PAD, y - 11, 10, 10, fill)
    t(PAD + 18, y, escape(code), size, FG, 600, font=MONO)
    t(PAD + 86, y, status, size, fill if fill != EMPTY else DIM, 600)
    return para(y, text, size, DIM, PAD + 196)

def keyed(y, xs, vals, size=15.0, fill=FG, anchors=None, lh=19):
    anchors = anchors or ["start"] * len(vals)
    for x, v, a in zip(xs, vals, anchors):
        t(x, y, escape(str(v)), size, fill, 400, a)
    return y + lh

def pr_table(y, prs, cols=3, size=13.0, lh=17.5):
    cw = (W - 2 * PAD) / cols
    per = (len(prs) + cols - 1) // cols
    top = y
    for i, p in enumerate(prs):
        c, rw = divmod(i, per)
        x = PAD + c * cw
        yy = top + rw * lh
        r(x, yy - 8, 6, 6, GREEN if p["state"] == "MERGED" else RED)
        t(x + 10, yy, f'#{p["number"]}', size, FG, 600, font=MONO)
        t(x + 52, yy, p["closed"][5:], size - 1.5, DIM, font=MONO)
        t(x + 92, yy, escape(cut(p["title"], 30)), size, FG)
        t(x + cw - 8, yy, f'+{p["additions"]}/-{p["deletions"]}', size - 1.5, DIM, 400, "end", MONO)
    return top + per * lh


y = 55
t(PAD, y, "RO Miyoo progress", 31, FG, 600)
t(W - PAD, y, f"Overall {overall:.2f}%", 31, FG, 700, "end", MONO)
segbar(PAD, 76, overall, nseg=99, sw=10, gap=3, h=15)
t(PAD, 120, f"Content {world_pct:.1f}% · Engine {engine_pct:.1f}% · overall average {overall:.1f}% · against the whole "
            "single-player pre-renewal game", 17, DIM)
t(PAD, 147, "Content = catalogue slice ÷ whole catalogue. Engine = jobs, skills, NPC commands, host-tested service chains, "
            "item systems and co-op. Delivery gates are shown but not counted.", 17, DIM)
t(PAD, 186, f"{len(SLICE)} of {len(maps)} maps playable · {jobs_defined} of {len(JOBS)} job classes · "
            f"{len(implemented)} of {len(active_skills)} active class skills · no release yet", 20, "#d8dbe0")
t(PAD, 214, escape(f"YoshKoz/ro-miyoo main at {sha} ({date}). Catalogue from catalog/world.json (rAthena npc/pre-re at "
                   f"{rathena}), without guild, PvP and arena maps."), 16.5, DIM)
t(PAD, 238, "No Ragnarok client data is in this file.", 16.5, DIM)
for lx, col, lab in ((PAD, GREEN, "done"), (PAD + 94, YELLOW, "in progress / partial"), (PAD + 318, RED, "blocked"),
                     (PAD + 439, EMPTY, "not yet")):
    r(lx, 266, 14, 14, col)
    t(lx + 24, 279, lab, 17.5)

y = section(331, "Whole game milestones (ROADMAP.md)")
y = tiles(y, WHOLE)
t(PAD, y, "W1 is met. W3 is blocked on one accepted asset set (AGENTS.md); W4-W8 each have a first slice running ",
          17, DIM)
t(PAD, y + 24, "and the rows below measure how much. W9 is not planned: private development, no public distribution.",
          17, DIM)

y = section(y + 74, "Delivery gates (not counted)")
y = tiles(y, GATES, cols=6)
a2 = ("A2 is the real converted-service suite: 56/56 checks passed in PR #240." if real_suite else
      "A2 is the real converted-service suite implemented in PR #240, review pending.")
t(PAD, y, "A1 is the shared asset set in config/assets.lock.json. " + a2, 17, DIM)
t(PAD, y + 24, "S1, D1, C3 and R1 are open. Gates are shown as status, not counted in the score.", 17, DIM)

y = section(y + 74, "First outing (near term, not counted)")
y = tiles(y, FIRST)
t(PAD, y, "P3 is the device measurement on the Miyoo (#132); N2 waits on art source files (#137); N3 is met by ",
          17, DIM)
t(PAD, y + 24, "engine/test_route.c.", 17, DIM)

y = section(y + 74, "Two-player co-op (docs/co-op.md, not counted)")
y = tiles(y, COOP)
t(PAD, y, "C1: players[2], deterministic lockstep, checksum and the UDP session are built and covered by ",
          17, DIM)
t(PAD, y + 24, "engine/test_net.c. C2 and C3 are not built; a session between two devices is NOT RUN.", 17, DIM)

y = section(y + 80, f"World vs catalogue ({len(maps)} single-player maps)", f"{world_pct:.1f}%")
y = rows(y, world_rows)
t(PAD, y + 4, f"Playable: Prontera, Izlude, prt_fild00-09 and their interiors, plus the first Geffen, Mjolnir and Morroc "
              f"fields. {len(next_ring)} more maps are one warp away.", 17, DIM)
t(PAD, y + 30, "Quests are rAthena quest-database entries on a playable map. The Culvert Guard and the synthetic "
               "hunting/job-change chains complete end to end in host tests.", 17, DIM)

y = section(y + 80, f"Engine mechanics ({len(JOBS)} classes, NPC VM, systems, co-op)", f"{engine_pct:.1f}%")
y = rows(y, engine_rows)
t(PAD, y + 4, f"Classes: 39 of 39. Active skills: {len(implemented)} of {len(active_skills)}; all implemented skills are "
              f"exercised by engine/test_skills.c.", 17, DIM)
t(PAD, y + 30, f"NPC commands: {len(vm_covered)} of {len(vm_used)} used by the corrected-25 .rnpc slice; the census is "
               f"catalog/progress-model.json. Service chains: {len(service_done)} of {len(service_rows)} covered by host tests.",
           17, DIM)
t(PAD, y + 56, f"Systems: {len(system_done)} of {len(system_rows)} groups have host coverage. Co-op: C1 met, C2 and C3 "
               "open. Full item-database conversion and real-asset service checks are delivery gates.", 17, DIM)

# Device numbers are measured outside this repo's data; sources in ROADMAP.md and docs/perf-budget.md.
y = section(y + 86, "Device limits (Miyoo Mini Plus)")
for line in ("Hardware: Cortex-A7 2 x 1.2 GHz, 128 MB DDR3, 640x480, microSD; software rendering.",
             "RAM: budget under 48 MB resident. Last device run 19.0 MiB peak, 57.5-59.6 fps on prt_fild08 (2026-11-13).",
             f"Storage (2026-11-26 run): 25 staged maps = 1,369 MB (decor 1,291 MB). At ~55 MB per map {len(maps)} maps are ~{1369 / 25 * len(maps) / 1000:.0f} GB.",
             "Open: map-load time and RAM with many maps on the device are not measured yet (#132)."):
    t(PAD, y, escape(line), 17.5)
    y += 28

y += 34
# The short card ends here: remember its elements and the baseline of the closing map grid.
summary_el, summary_y = list(el), y

# --- Delivery gates, in full -------------------------------------------------
gate_rows = [
    ("A1", "accepted asset set", "blocked" if asset_state == "BLOCKED" else "met",
     f"config/assets.lock.json status {asset_state}. " + " ".join(asset_lock.get("blockingReasons", []))),
    ("A2", "real-asset service suite", "met" if real_suite else "open",
     "Real converted .rnpc service suite: 56/56 checks (Kafra, Smile Girl, Vurewell, Hollgrehenn, "
     "Swordman guild, Culvert) on corrected-25; PR #240, merged in #242."),
    ("S1", "save v11 migration", "met" if save_v11 else "open",
     f"Save version on main is {'11' if save_v11 else '10'}; the v11 TLV trailer reader, its fixture set and "
     "the SKILLS-chunk producer do not exist yet. Contract recorded in PR #244."),
    ("D1", "device world budget", "open",
     "Last device measurement is 2026-11-13 and predates the 25-map slice; RAM and map-load time for the "
     "slice on the device are NOT RUN (#132)."),
    ("C3", "two-device co-op", "open",
     "Two Miyoo units over WiFi are NOT RUN. C1 lockstep is built and host-tested; C2 host/join is not built."),
    ("R1", "release", "open",
     "Private development: a public release is not planned. The release guard still refuses client data and "
     "compiled NPC scripts."),
]
y = section(y, "Delivery gates — what each gate proves", "not counted")
for g, name, st, why in gate_rows:
    y = detail(y, g, st, f"{name}. {why}")
y = para(y + 4, "Gates are binary and are never averaged into the score: a blocked asset set cannot hide engine "
                "work, and engine work cannot pretend the catalogue is complete.", 16.0, DIM)

# --- Asset migration stages --------------------------------------------------
stages = [
    ("Inventory and preserve", "partial",
     "G14 handoff received; 254,622 transport files verified; corrected-25 has 27,711 runtime files; content "
     "comparison still open."),
    ("Select shared baseline", "open",
     "No single asset-set ID is accepted. corrected-25 is the leading candidate after 56/56 real service checks; "
     "development proceeds against any candidate, which is why per-map checks have no baseline."),
    ("Enforce safe conversion", "blocked",
     "NOT COMPLETE. Preflight must prove source identity, extractor output, formats, map completeness and no "
     "overlap, with positive and negative tests. Coordinate the overlapping P0 work in #216."),
    ("Expand playable coverage", "open",
     "Each candidate map still needs rendering, monster, reachability, memory and device evidence. Validation "
     "runs per candidate set."),
]
y = section(y + 22, "Asset migration and map coverage (ROADMAP.md)")
for name, st, txt in stages:
    y = detail(y, "", st, f"{name}. {txt}")
y = para(y + 4, "Map count, reachability or catalogue connectivity is not proof that a map is installed or playable. "
                "The local workspace holds 3-, 14- and 25-map candidates; ownership hashes still disagree.", 16.0, DIM)

# --- W ladder ----------------------------------------------------------------
WL = [
    ("W1", "data pipeline", "met",
     "Convert a user's legally obtained data.grf locally, world catalogue, asset gate, release guard.",
     "P1, P2 and P5 pass."),
    ("W2", "world budget", "open",
     "Load one map at a time and measure RAM, load time and storage.",
     "Every map loads on the Miyoo inside under 48 MB resident. Decor cache pressure and a real "
     "48 MB measurement are open; decor PNGs are already 32.3% smaller in RGB565-exact storage."),
    ("W3", "all maps", "blocked",
     "All 526 maps convert, load and link by warp.",
     "mapcheck and region_gate pass for the whole catalogue against one candidate asset set."),
    ("W4", "monsters", "partly",
     "All 516 species, their spawns and boss/MVP behaviour.",
     "every catalogue spawn line runs. Now: 57 of 516 species, 175 of 3,837 spawn lines."),
    ("W5", "NPC scripts", "partly",
     "NPC scripts run from the catalogue (tools/ro_npc.py, engine/npcvm.c).",
     "every script NPC on a playable map talks and acts. Now: 367 of 8,615 NPCs, 72 of 112 commands "
     "used by the slice."),
    ("W6", "quests", "partly",
     "Quests can be finished, including job-change and access quests.",
     "every quest NPC chain completes in a host test. Now: 174 of 2,777 quests on playable maps; the "
     "Culvert Guard and synthetic hunting/job-change chains complete."),
    ("W7", "jobs + skills", "partly",
     "All 39 classes and their skills: first, second and transcendent jobs, Super Novice, Gunslinger, Ninja, "
     "Taekwon, Star Gladiator, Soul Linker.",
     "job change and every skill are tested. Now: 39 of 39 classes, 64 of 369 active skills."),
    ("W8", "items + systems", "partly",
     "Equipment, cards, refining, status effects, crafting and pets.",
     "the item database loads in full. Now: 8 of 8 system groups have host coverage; a full item_db "
     "load is a conversion run and remains a delivery gate."),
    ("W9", "full release", "open",
     "Full-world release ZIP without client data.",
     "one verified candidate on the device. Not planned; retained as historical backlog."),
]
y = section(y + 22, "W ladder — the whole game")
for code, name, st, what, when in WL:
    y = detail(y, code, st, f"{name}. {what} Done when: {when}")

# --- Integration lanes -------------------------------------------------------
LANES = [
    ("B01-B07", "Inventory bound, map identifiers, 16-yaw checkpoint, job curves, region fixtures, save inspection, "
                "long NPC menus", "merged (#226-#232)"),
    ("B08", "Overlap-safe copyarray in the NPC compiler and VM", "merged (#238, #242)"),
    ("B09", "Pre-renewal service builtins and a real .rnpc service/quest suite", "merged (#240, #242)"),
    ("B10-B11", "NPC positions on matching map layouts; talking distance from 2 to 3 tiles", "not ported"),
    ("B12", "Route refine and quest state across a cold reload", "merged (#239, #242)"),
    ("B13-B14", "Host yaw matrix and monster/asset audit", "merged (#235-#236)"),
    ("B15", "Monster modes and AI; monster database for all maps", "not ported"),
    ("B16", "20 extra active skills (64 to 84), skill points and skill tree", "not ported"),
    ("B17", "Passive skills, masteries, racial modifiers, shop prices", "not ported"),
    ("B18", "Cards from 20 to 80, full equipment and card database, several cards on one item", "not ported"),
    ("B19", "Save extension for skills, cards and pets", "blocked until save version 11 exists"),
    ("B20", "Job bodies, headgear and weapon overlays, loot icons", "not ported"),
    ("B21", "Quest tab, timers for active effects, warp compass", "not ported"),
    ("B22", "Music coverage per map, conversion per region, sound effects", "not ported"),
    ("B23", "Packed decor (25 maps: 707 to 126 MiB) and measurement of memory on the device", "not ported"),
]
y = section(y + 22, "G14 integration lanes")
for code, what, st in LANES:
    t(PAD, y, escape(code), 15.5, FG, 600, font=MONO)
    t(PAD + 118, y, escape(what), 15.5, FG)
    t(W - PAD, y, escape(st), 15.0, DIM, 400, "end")
    y += 22

# --- Tracker close-out -------------------------------------------------------
TRACKER = [
    ("#137", "N2", "blocked", "Job bodies, ground drops, headgear. Novice/Swordman/Knight bodies drawn; per-item ground "
                              "art and headgear layering blocked on permitted .spr/.act pairs with provenance."),
    ("#138", "N3", "met", "One complete early-game route: Prontera -> prt_fild08 (fight, loot) -> prt_in (sell, buy, "
                          "equip) -> back -> save/reload, driven by engine/test_route.c."),
    ("#139", "N4", "open", "First GitHub release: not planned, private development."),
    ("#153", "C1-C3", "partly", "Two-player co-op: C1 built and tested; C2 not built; C3 NOT RUN."),
    ("#160", "W2", "open", "Full-world device budget: one-map streaming exists; a real 48 MB measurement is open."),
    ("#161", "W3", "blocked", "All 526 maps: candidate sets differ; catalogue connectivity is not conversion."),
    ("#162", "W4", "partly", "All monsters: 57 of 516 species, 175 of 3,837 spawn lines."),
    ("#163", "W5", "partly", "NPC scripts: 367 of 8,615 NPCs, 72 of 112 commands used by the slice."),
    ("#164", "W6", "partly", "Quests: 174 of 2,777 on playable maps; first chains and Culvert Guard complete."),
    ("#165", "W7", "partly", "Jobs and skills: 39 of 39 classes, 64 of 369 active skills."),
    ("#166", "W8", "partly", "Items and systems: capacity and systems done; a full item_db load is a conversion run."),
    ("#167", "W9", "open", "Full-world release: not planned; historical backlog."),
    ("#215", "map QA", "open", "G14 map QA marathon: static checks in tools/asset_gate.py; visual review and every device "
                                "row are NOT RUN."),
    ("#216", "P0 gate", "partly", "Asset drift, conversion gate and misleading QA PASS: done except the local asset "
                                   "action; regenerating three RDE2 files is a private asset step."),
]
y = section(y + 22, "Tracker close-out (2026-12-02): every former issue and where it is tracked")
y = keyed(y, [PAD, PAD + 70, PAD + 150], ["issue", "tracked as", "status"], 14.0, DIM)
for iss, as_, st, txt in TRACKER:
    y = detail(y, iss, st, f"{as_}. {txt}", 15.5)
y = para(y + 4, "The GitHub issue tracker was cleared on 2026-12-02 by owner instruction; closing an issue meant "
                "'tracked as a roadmap step', never 'done'. Reopen an issue only when a step becomes the next thing to build.",
         16.0, DIM)

# --- Per-map detail ----------------------------------------------------------
y = section(y + 22, f"Per-map detail: the {len(SLICE)} playable maps (catalog/world.json)", f"{len(SLICE)}/{len(maps)}")
mxs = [PAD, PAD + 150, PAD + 300, PAD + 390, PAD + 480, PAD + 570, PAD + 655, PAD + 750]
y = keyed(y, mxs, ["map", "region", "warps out", "spawns", "species", "shops", "NPCs", "quests"], 14.0, DIM)
for name in SLICE:
    m = maps[name]
    y = keyed(y, mxs, [name, m["region"] or "-", len(m["warps_out"]), len(m["spawns"]),
                       len({s[0] for s in m["spawns"]}), len(m["shops"]), sum(m["npcs"].values()), m["quests"]],
              14.5, FG, lh=17.5)
y = para(y + 6, "One warp away: " + ", ".join(next_ring) + ".", 15.5, DIM)
y = para(y + 2, "Playable slice: Prontera, Izlude, prt_fild00-09 and their interiors, plus the first Geffen, Mjolnir and "
                "Morroc fields. Quests are rAthena quest-database entries on a playable map.", 15.5, DIM)

# --- Pull request ledger -----------------------------------------------------
if ledger:
    y = section(y, "Pull request ledger: every closed PR", f"{ledger['count']} closed")
    summary = (f"{ledger['merged']} merged, {ledger['closed_unmerged']} closed without merge, "
               f"+{fmtn(ledger['additions'])}/-{fmtn(ledger['deletions'])} lines in merged PRs, "
               f"{ledger['first_created']} to {ledger['last_closed']}.")
    y = para(y, summary, 17.0, "#d8dbe0")
    PHASES = [
        (14, 61, "Foundation and playtest loop", "Prontera slice, decor, audio, shops, camera, playtest dossier"),
        (62, 80, "Packaging, QA gates, Track A", "Miyoo SDK, startup gates, jobs, equipment, save v8"),
        (86, 123, "14-map slice and device evidence", "screenshot showcase, scanner guards, region gate, local SDK"),
        (124, 157, "Content pipeline, NPC VM, co-op", "world catalogue, NPC scripts, save v9, release guard, co-op"),
        (158, 214, "Roadmap re-scope to the whole game", "25 maps, LAB-001..005, G14 audit, 39 classes"),
        (217, 246, "Policy, catalogue, save v11", "software-only boundary, acceptance gates, G14 merge"),
    ]
    y = keyed(y, [PAD, PAD + 70, PAD + 444, PAD + 640], ["PRs", "phase", "result", "scope"], 14.0, DIM)
    for lo, hi, name, txt in PHASES:
        grp = [p for p in ledger["prs"] if lo <= p["number"] <= hi]
        m = sum(1 for p in grp if p["state"] == "MERGED")
        y = keyed(y, [PAD, PAD + 70, PAD + 444, PAD + 640],
                  [f"#{lo}-#{hi}", name, f"{m} merged / {len(grp) - m} closed", txt],
                  14.5, FG, lh=19)
    y += 12
    y = keyed(y, [PAD, PAD + 700], ["green = merged, red = closed without merge; date = close date", "diff lines"], 13.5, DIM)
    y = pr_table(y + 4, ledger["prs"])

    closed = [p for p in ledger["prs"] if p["state"] == "CLOSED"]
    norm = lambda s: re.sub(r"[^a-z0-9]+", " ", s.lower()).strip()
    merged_by_title = {}
    for p in ledger["prs"]:
        if p["state"] == "MERGED":
            merged_by_title.setdefault(norm(p["title"]), p["number"])
    y = section(y + 18, f"Closed without merge: {len(closed)}", "replaced or regrouped")
    y = para(y, "Most closed PRs were superseded, rebased or folded into a later lane. A blank arrow means no merged PR "
                "carries the same title; check the branch before assuming the work was dropped.", 15.5, DIM)
    for p in closed:
        repl = merged_by_title.get(norm(p["title"]))
        note = f" -> merged as #{repl}" if repl else " -> no merged PR with the same title"
        t(PAD, y, f"#{p['number']}", 15.0, FG, 600, font=MONO)
        t(PAD + 62, y, p["closed"], 14.0, DIM, font=MONO)
        y = para(y, cut(p["title"], 96) + note, 15.0, FG, PAD + 150, 19)
    y = para(y + 2, "Known replacements: #147 -> #148; #73 -> #77; #81/#82 -> #86; #154/#155 -> #225; LAB #178-#185 -> "
                    "#186/#187.", 15.5, DIM)

    G14 = [
        ("archive", "167,979 lines of handoff record; deliberately not blindly merged."),
        ("review", "Individual lanes #226-#233; the ported set was integrated in #242."),
        ("host rerun", "Route 35/35, real NPC quests 56/56, shops and all 400 yaw captures passed on the 25-map candidate."),
        ("failure", "The same candidate failed the broad content test: 591/602."),
        ("still open", "Physical Miyoo acceptance, one accepted asset set, and the v10-to-v11 save migration."),
    ]
    y = section(y + 22, "G14 handoff (#234): what it contains and what it does not prove")
    for k, txt in G14:
        t(PAD, y, k, 15.5, FG, 600, font=MONO)
        y = para(y, txt, 15.5, FG, PAD + 120, 21)
else:
    y = section(y, "Pull request ledger")
    y = para(y, "catalog/pr-ledger.json is missing; run the command recorded in that file to regenerate it.", 16.0, RED)

def world_map(y):
    """Closing map grid, drawn on the element list that is active when it is called."""
    t(PAD, y, f"World map: {len(SLICE)} of {len(maps)} single-player maps playable ({100 * len(SLICE) / len(maps):.1f}%)",
      22, FG, 600)
    r(PAD, y + 14, W - 2 * PAD, 1, LINE)
    t(PAD, y + 52, f"One cell per map with content in catalog/world.json at rAthena {rathena}. One warp away = linked "
                   "from a playable map.", 17, DIM)
    cells = [GREEN] * len(SLICE) + [YELLOW] * len(next_ring) + [EMPTY] * (len(maps) - len(SLICE) - len(next_ring))
    cols, cs, cg = 48, 20, 3
    gy = y + 72
    for i, c in enumerate(cells):
        r(PAD + (i % cols) * (cs + cg), gy + (i // cols) * (cs + cg), cs, cs, c)
    lgx = PAD + cols * (cs + cg) + 20
    for j, (c, lab) in enumerate(((GREEN, f"{len(SLICE)} playable"), (YELLOW, f"{len(next_ring)} one warp away"),
                                  (EMPTY, f"{len(cells) - len(SLICE) - len(next_ring)} not yet"))):
        r(lgx, gy + 4 + j * 32, 14, 14, c)
        t(lgx + 24, gy + 17 + j * 32, lab, 17.5)
    return int(gy + ((len(cells) + cols - 1) // cols) * (cs + cg) + 24)

def write_svg(path, els, height):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{height}" viewBox="0 0 {W} {height}">'
           f'<rect width="{W}" height="{height}" fill="{BG}"/>' + "".join(els) + "</svg>\n")
    Path(path).write_text(svg, encoding="utf-8")

detail_el = el
H = world_map(y + 34)
if out_detail:
    write_svg(out_detail, detail_el, H)
    print(f"detail card H {H}")
el = summary_el
H = world_map(summary_y)
write_svg(out, el, H)
print(f"overall {overall:.2f} content {world_pct:.1f} engine {engine_pct:.1f} H {H}")
print([(x["label"], x["num"], x["den"]) for x in world_rows + engine_rows])
print("next ring", next_ring)
