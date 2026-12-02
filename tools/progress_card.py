"""Render docs/media/progress.svg: whole-game progress of the single-player pre-renewal port.

usage: progress_card.py <repo> <skill_tree.yml> <out.svg> <sha> <date>
skill_tree.yml is rAthena db/pre-re/skill_tree.yml at the commit in catalog/world.json;
skill_db.yml is read next to it. The staged map list is read from tools/ro_assets.sh, so the
card cannot drift from the asset pipeline. No client data is needed or embedded.
"""
import json
import re
import sys
from html import escape
from pathlib import Path

repo, tree_path, out, sha, date = sys.argv[1:6]
repo = Path(repo)

GREEN, YELLOW, RED, EMPTY = "#5aa845", "#d8a72c", "#d9534f", "#2a2d35"
BG, FG, DIM, LINE = "#17181c", "#e6e8ec", "#8f95a0", "#2e3138"
SANS = "Inter, 'Segoe UI', system-ui, -apple-system, Helvetica, Arial, sans-serif"
MONO = "'JetBrains Mono', 'SFMono-Regular', Consolas, 'Liberation Mono', monospace"
W, PAD = 1340, 26

world = json.loads((repo / "catalog/world.json").read_text(encoding="utf-8"))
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
avg = lambda rs: sum(r["pct"] for r in rs) / len(rs)
world_pct, job_pct = avg(world_rows), avg(job_rows)
overall = (world_pct + job_pct) / 2

# Whole-game milestones (ROADMAP.md). Status only; the percentage comes from the measured rows.
WHOLE = [("W1", "data pipeline", "met"), ("W2", "world budget", "open"), ("W3", "all maps", "blocked"),
         ("W4", "monsters", "partly"), ("W5", "NPC scripts", "partly"), ("W6", "quests", "partly"),
         ("W7", "jobs + skills", "partly"), ("W8", "items + systems", "partly"), ("W9", "full release", "open")]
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

y = 55
t(PAD, y, "RO Miyoo progress", 31, FG, 600)
t(W - PAD, y, f"Overall {overall:.2f}%", 31, FG, 700, "end", MONO)
segbar(PAD, 76, overall, nseg=99, sw=10, gap=3, h=15)
t(PAD, 120, f"World vs catalogue {world_pct:.1f}% · Jobs and skills {job_pct:.1f}% · against the whole single-player "
            "pre-renewal game", 17, DIM)
t(PAD, 147, "Overall = average of the two measured areas; each area = average of its rows. Milestone tiles show status "
            "and are not counted.", 17, DIM)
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
t(PAD, y + 30, "Quests are rAthena quest-database entries on a playable map; one chain, the Culvert Guard Poring quest, "
               "completes end to end.", 17, DIM)

y = section(y + 80, f"Jobs and skills ({len(JOBS)} pre-renewal classes)", f"{job_pct:.1f}%")
y = rows(y, job_rows)
t(PAD, y + 4, "Classes include transcendent, Super Novice, Gunslinger, Ninja, Taekwon, Star Gladiator and Soul "
              "Linker.", 17, DIM)
t(PAD, y + 30, f"Skills: active tree entries only ({len(skills) - len(active_skills)} passive entries excluded); "
               f"all {len(implemented)} skills in the engine are exercised by engine/test_skills.c.", 17, DIM)

# Device numbers are measured outside this repo's data; sources in ROADMAP.md and docs/perf-budget.md.
y = section(y + 86, "Device limits (Miyoo Mini Plus)")
for line in ("Hardware: Cortex-A7 2 x 1.2 GHz, 128 MB DDR3, 640x480, microSD; software rendering.",
             "RAM: budget under 48 MB resident. Last device run 19.0 MiB peak, 57.5-59.6 fps on prt_fild08 (2026-11-13).",
             f"Storage (2026-11-26 run): 25 staged maps = 1,369 MB (decor 1,291 MB). At ~55 MB per map {len(maps)} maps are ~{1369 / 25 * len(maps) / 1000:.0f} GB.",
             "Open: map-load time and RAM with many maps on the device are not measured yet (#132)."):
    t(PAD, y, escape(line), 17.5)
    y += 28

y += 34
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
H = int(gy + ((len(cells) + cols - 1) // cols) * (cs + cg) + 24)

svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">'
       f'<rect width="{W}" height="{H}" fill="{BG}"/>' + "".join(el) + "</svg>\n")
Path(out).write_text(svg, encoding="utf-8")
print(f"overall {overall:.2f} world {world_pct:.1f} jobs {job_pct:.1f} H {H}")
print([(x["label"], x["num"], x["den"]) for x in world_rows + job_rows])
print("next ring", next_ring)
