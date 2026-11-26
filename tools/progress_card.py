"""Render docs/media/progress.svg from catalog/world.json, engine sources and rAthena's pre-re skill_tree.yml.

usage: progress_card.py <repo> <skill_tree.yml> <out.svg> <sha> <date>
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
maps = world["maps"]
tot = world["totals"]
SLICE = ["prontera", *[f"prt_fild{i:02d}" for i in range(1, 9)], "prt_in", "izlude", "izlude_in", "prt_church", "prt_castle"]
content = [k for k, v in maps.items() if v["status"] == "content"]
sl = [maps[k] for k in SLICE]
next_ring = sorted({w[2] for m in sl for w in m["warps_out"]} - set(SLICE))
next_ring = [k for k in next_ring if k in maps and maps[k]["status"] == "content"]

species_all = {s[0] for k in content for s in maps[k]["spawns"]}
species_sl = {s[0] for m in sl for s in m["spawns"]}
spawn_lines_sl = sum(len(m["spawns"]) for m in sl)
shops_sl = sum(len(m["shops"]) for m in sl)
warps_sl = sum(len(m["warps_out"]) for m in sl)

src = "".join((repo / f).read_text(encoding="utf-8") for f in ("engine/core.c", "engine/core.h", "engine/ro_jobs.c"))
used = set(re.findall(r"\b(?:NV|SM|MG|AC|AL|MC|TF|KN|WZ|HT|PR|BS|AS|CR|MO|SA|RG|AM|BA|DC)_[A-Z][A-Z_]+\b", src))

FIRST = {"Novice", "Swordman", "Mage", "Archer", "Acolyte", "Merchant", "Thief"}
SECOND = {"Knight", "Wizard", "Hunter", "Priest", "Blacksmith", "Assassin", "Crusader", "Monk", "Sage", "Rogue",
          "Alchemist", "Bard", "Dancer"}
tree = {}
job = None
lines = Path(tree_path).read_text(encoding="utf-8").splitlines()
for i, ln in enumerate(lines):
    if m := re.match(r"  - Job: (\w+)", ln):
        job = m.group(1)
        tree.setdefault(job, [])
    elif job and (m := re.match(r"      - Name: (\w+)", ln)):
        nxt = lines[i + 2] if i + 2 < len(lines) else ""
        if not m.group(1).startswith("WE_") and "Exclude: true" not in nxt:
            tree[job].append(m.group(1))
sk_first = sorted({s for j in FIRST for s in tree[j]})
sk_second = sorted({s for j in SECOND for s in tree[j]} - set(sk_first))
done_first = [s for s in sk_first if s in used]
done_second = [s for s in sk_second if s in used]

jobs_defined = len(re.findall(r"\{\s*RO_JOB_\w+,\s*\"", (repo / "engine/ro_jobs.c").read_text(encoding="utf-8")))

# Roadmap steps from ROADMAP.md and open issues #132-#139 (met 1, partly 0.5, open 0, blocked 0).
STEPS = [
    ("P1", "own data.grf", "met"), ("P2", "catalogue", "met"), ("P3", "RAM / load", "open"),
    ("P4", "region gate", "partly met"), ("P5", "release guard", "met"),
    ("N1", "combat reads", "partly met"), ("N2", "job art", "blocked"), ("N3", "early route", "open"),
    ("N4", "1st release", "open"),
]
score = {"met": 1, "partly met": 0.5, "open": 0, "blocked": 0}
ms_pct = 100 * sum(score[s] for *_, s in STEPS) / len(STEPS)

def row(label, num, den, fmt=None, blocked=False):
    return dict(label=label, num=num, den=den, pct=100 * num / den, fmt=fmt, blocked=blocked)

world_rows = [
    row("Content maps converted and playable", 14, len(content)),
    row("Catalogue warps leaving those maps", warps_sl, tot["warps"]),
    row("Catalogue shops on those maps", shops_sl, tot["shops"]),
    row("Monster species spawning there", len(species_sl), len(species_all)),
    row("Monster spawn lines there", spawn_lines_sl, tot["spawn_lines"]),
]
job_rows = [
    row("Jobs with stats and job change", jobs_defined, 21),
    row("Novice + first-job skills used", len(done_first), len(sk_first)),
    row("Second-job skills used", len(done_second), len(sk_second)),
]
avg = lambda rs: sum(r["pct"] for r in rs) / len(rs)
world_pct, job_pct = avg(world_rows), avg(job_rows)
overall = (ms_pct + world_pct + job_pct) / 3

el = []
def t(x, y, s, size=17, fill=FG, weight=400, anchor="start", font=SANS):
    el.append(f'<text x="{x}" y="{y}" font-family="{font}" font-size="{size}" fill="{fill}" font-weight="{weight}" '
              f'text-anchor="{anchor}">{s}</text>')
def r(x, y, w, h, fill, rx=0):
    el.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}" rx="{rx}"/>')
def segbar(x, y, pct, nseg=40, sw=11, gap=2, h=11, blocked=False):
    n = round(pct * nseg / 100)
    if pct > 0: n = max(n, 1)
    if pct < 100: n = min(n, nseg - 1)
    col = GREEN if pct >= 100 else YELLOW
    for i in range(nseg):
        fill = col if i < n else (RED if blocked and i == 0 else EMPTY)
        r(x + i * (sw + gap), y, sw, h, fill)
def fmtn(n): return f"{n:,}"
def section(y, title, pct):
    t(PAD, y, escape(title), 22, FG, 600)
    t(W - PAD, y, f"{pct:.1f}%", 21, FG, 700, "end")
    r(PAD, y + 14, W - 2 * PAD, 1, LINE)
    return y + 48
def rows(y, rs):
    for rr in rs:
        t(PAD, y, escape(rr["label"]), 18)
        segbar(466, y - 12, rr["pct"], blocked=rr["blocked"])
        t(W - PAD, y, f'{rr["pct"]:.2f}% {fmtn(rr["num"])}/{fmtn(rr["den"])}', 15, FG, 400, "end", MONO)
        y += 28.5
    return y

y = 55
t(PAD, y, "RO Miyoo progress", 31, FG, 600)
t(W - PAD, y, f"Overall {overall:.2f}%", 31, FG, 700, "end", MONO)
segbar(PAD, 76, overall, nseg=99, sw=10, gap=3, h=15)
t(PAD, 120, f"Roadmap steps {ms_pct:.1f}% · World vs catalogue {world_pct:.1f}% · Jobs and skills {job_pct:.1f}%", 17, DIM)
t(PAD, 147, "Overall = average of the three areas; each area = average of its rows (steps: met 1, partly 0.5, open or "
            "blocked 0).", 17, DIM)
t(PAD, 186, f"Roadmap: {sum(score[s] for *_, s in STEPS):g} of 9 steps · 14 of {len(content)} maps playable · "
            f"{len(done_first) + len(done_second)} class skills · no release yet", 20, "#d8dbe0")
t(PAD, 214, escape(f"YoshKoz/ro-miyoo main at {sha} ({date}). Catalogue from catalog/world.json (rAthena "
                   f"{world['reference']['rathena_commit'][:7]}); skills = rAthena skill names in the engine source."), 16.5, DIM)
t(PAD, 238, "No Ragnarok client data is in this file.", 16.5, DIM)
for lx, col, lab in ((PAD, GREEN, "done"), (PAD + 94, YELLOW, "in progress / partial"), (PAD + 318, RED, "blocked"),
                     (PAD + 439, EMPTY, "not yet")):
    r(lx, 266, 14, 14, col)
    t(lx + 24, 279, lab, 17.5)

y = section(331, "Roadmap steps (ROADMAP.md)", ms_pct)
tw, tg = (W - 2 * PAD - 8 * 6) / 9, 6
for i, (k, name, st) in enumerate(STEPS):
    x = PAD + i * (tw + tg)
    fill = {"met": GREEN, "partly met": YELLOW, "blocked": RED}.get(st, EMPTY)
    dark = fill != EMPTY
    r(x, y - 12, tw, 68, fill)
    t(x + 12, y + 10, k, 16, "#1b1d21" if dark else FG, 700, font=MONO)
    t(x + 12, y + 34, escape(name), 15, "#1b1d21" if dark else DIM)
    t(x + tw - 10, y + 10, st, 14, "#1b1d21" if dark else FG, 600, "end")
y += 84
t(PAD, y, "P1-P5: client-data plan. N1-N4: first outing. P4 tools done, device soak open (#133). N1 damage numbers "
          "merged, #136 open. N2 waits", 17, DIM)
t(PAD, y + 26, "on art source files (#137). P3 RAM and map-load measurement on the Miyoo is open (#132).", 17, DIM)

y = section(y + 82, "World vs catalogue (578 content maps)", world_pct)
y = rows(y, world_rows)
t(PAD, y + 4, f"The slice: prontera, prt_fild01-08, prt_in, izlude, izlude_in, prt_church, prt_castle. "
              f"{len(next_ring)} more content maps are one warp away.", 17, DIM)

y = section(y + 62, "Jobs and skills (pre-renewal, 21 jobs)", job_pct)
y = rows(y, job_rows)
t(PAD, y + 4, escape(f"Denominators: own skills per job in rAthena db/pre-re/skill_tree.yml, wedding and excluded "
                     f"skills left out. A name in the source is an upper bound."), 17, DIM)

y += 62
t(PAD, y, f"World map: 14 of {len(content)} content maps playable ({100 * 14 / len(content):.1f}%)", 22, FG, 600)
r(PAD, y + 14, W - 2 * PAD, 1, LINE)
t(PAD, y + 52, "One cell per map with content in catalog/world.json, counted at rAthena "
               f"{world['reference']['rathena_commit'][:7]}. One warp away = linked from the slice.", 17, DIM)
cells = [GREEN] * 14 + [YELLOW] * len(next_ring) + [EMPTY] * (len(content) - 14 - len(next_ring))
cols, cs, cg = 48, 20, 3
gy = y + 72
for i, c in enumerate(cells):
    r(PAD + (i % cols) * (cs + cg), gy + (i // cols) * (cs + cg), cs, cs, c)
lgx = PAD + cols * (cs + cg) + 20
for j, (c, lab) in enumerate(((GREEN, f"{14} playable"), (YELLOW, f"{len(next_ring)} one warp away"),
                              (EMPTY, f"{len(content) - 14 - len(next_ring)} not yet"))):
    r(lgx, gy + 4 + j * 32, 14, 14, c)
    t(lgx + 24, gy + 17 + j * 32, lab, 17.5)
H = gy + ((len(cells) + cols - 1) // cols) * (cs + cg) + 24

svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">'
       f'<rect width="{W}" height="{H}" fill="{BG}"/>' + "".join(el) + "</svg>\n")
Path(out).write_text(svg, encoding="utf-8")
print(f"overall {overall:.2f} ms {ms_pct:.1f} world {world_pct:.1f} jobs {job_pct:.1f}")
print("rows", [(x["label"], x["num"], x["den"]) for x in world_rows + job_rows])
print("next ring", len(next_ring), next_ring)
print("unmatched used", sorted(used - set(sk_first) - set(sk_second)))
