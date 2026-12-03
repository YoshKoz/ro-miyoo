#!/usr/bin/env python3
"""Read-only Markdown dashboard for /home/g14/ro-miyoo-shared/workpackages/ (v2.2).

IMPORTANT: This script is ONLY a visual status dashboard over the Markdown tables.
It does NOT verify Git SHAs, test logs, patch integrity, or technical dependencies.
Execution control (task selection, 1-at-a-time GPU locking, timeouts, max 3 retries,
test verification, Gemma diff-review, and checkpointing) belongs exclusively to the
dedicated execution chain.
"""
import re
from collections import Counter
from pathlib import Path

BASE = Path(__file__).resolve().parent
QUEUES = [
    ("Lokale AI (Swift+Gemma4)", "queue-local-ai.md"),
    ("Codex (PARKED)",           "queue-codex.md"),
    ("AG Neon Medium",           "queue-antigravity-neon-medium.md"),
    ("AG Neon High",             "queue-antigravity-neon-high.md"),
    ("AG Opus Medium",           "queue-antigravity-opus-medium.md"),
    ("AG Opus High",             "queue-antigravity-opus-high.md"),
]

ROW_RE = re.compile(
    r"^\|\s*([A-Z0-9-]+)\s*\|[^|]*\|[^|]*\|[^|]*\|[^|]*\|"
    r"\s*(TODO|IN_PROGRESS|TESTED|REVIEW_PENDING|DONE|BLOCKED|PARKED)\s*\|"
    r"\s*(PASS|FAIL|NOT_RUN|N/A|BLOCKED)\s*\|"
    r"\s*(PASS|FAIL|NOT_RUN|N/A|BLOCKED)\s*\|"
    r"\s*(PASS|FAIL|NOT_RUN|N/A|BLOCKED)\s*\|"
    r"\s*(PASS|FAIL|NOT_RUN|N/A|BLOCKED)\s*\|"
    r"\s*(PASS|FAIL|NOT_RUN|N/A|BLOCKED)\s*\|"
)

grand = Counter()
ev_pass = Counter()
local_wip = []

print("=== RO-MIYOO WERKPAKKETTEN DASHBOARD (v2.2 — read-only overzicht) ===\n")
print(f"{'AI-Lane':26s} {'DONE':>4s} {'REVP':>4s} {'TEST':>4s} {'WIP':>4s} {'BLK':>4s} {'PARK':>4s} {'TODO':>4s} {'TOT':>4s} | {'Host':>4s} {'QEMU':>4s} {'Real':>4s} {'Vis':>4s} {'Miyo':>4s}")
print("-" * 102)
for label, fname in QUEUES:
    p = BASE / fname
    c = Counter()
    e = Counter()
    if p.exists():
        for line in p.read_text(encoding="utf-8").splitlines():
            m = ROW_RE.match(line)
            if m:
                tid, st = m.group(1), m.group(2)
                c[st] += 1
                if fname == "queue-local-ai.md" and st == "IN_PROGRESS":
                    local_wip.append(tid)
                for idx, key in enumerate(("host", "qemu", "assets", "vis", "miyoo"), start=3):
                    if m.group(idx) == "PASS":
                        e[key] += 1
    tot = sum(c.values())
    grand.update(c)
    ev_pass.update(e)
    print(
        f"{label:26s} {c['DONE']:4d} {c['REVIEW_PENDING']:4d} {c['TESTED']:4d} {c['IN_PROGRESS']:4d} "
        f"{c['BLOCKED']:4d} {c['PARKED']:4d} {c['TODO']:4d} {tot:4d} | "
        f"{e['host']:4d} {e['qemu']:4d} {e['assets']:4d} {e['vis']:4d} {e['miyoo']:4d}"
    )

print("-" * 102)
gtot = sum(grand.values())
print(
    f"{'TOTAAL':26s} {grand['DONE']:4d} {grand['REVIEW_PENDING']:4d} {grand['TESTED']:4d} {grand['IN_PROGRESS']:4d} "
    f"{grand['BLOCKED']:4d} {grand['PARKED']:4d} {grand['TODO']:4d} {gtot:4d} | "
    f"{ev_pass['host']:4d} {ev_pass['qemu']:4d} {ev_pass['assets']:4d} {ev_pass['vis']:4d} {ev_pass['miyoo']:4d}"
)
print("\nOpmerking: Dit script is alleen een dashboard (geen uitvoeringscontroller).")
if len(local_wip) > 1:
    print(f"[LET OP] Meerdere lokale taken staan op IN_PROGRESS ({', '.join(local_wip)}) — draai max. 1 Swift/Gemma-taak tegelijk!")
