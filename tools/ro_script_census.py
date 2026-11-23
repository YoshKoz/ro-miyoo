#!/usr/bin/env python3
"""Count which rAthena script commands the pre-renewal NPC scripts use.

The NPC script interpreter (plan phase 3) implements a subset of the rAthena
script language. This tool picks that subset from evidence: it walks the
scripts the pre-renewal server loads, finds every script body and counts the
commands in it. The command names come from rAthena's own command table
(BUILDIN_DEF in src/map/script.cpp), so a variable or a label is never counted
as a command.

    python3 tools/ro_script_census.py RATHENA [--maps prontera,izlude] [--top 40] [--json OUT]

RATHENA is a checkout at the commit pinned in docs/sources.md, with npc/ and
src/map/script.cpp present. --maps keeps only scripts placed on those maps
(floating scripts and global functions are then left out).

The report lists each command with the number of scripts using it, and the
number of scripts an interpreter would run completely if it implemented the
commands down to that row. Read-only: it writes nothing but --json.
"""

import argparse
import json
import re
import sys
from collections import Counter
from pathlib import Path

ROOT_CONF = "npc/pre-re/scripts_main.conf"
BUILDIN_RE = re.compile(r'^\s*BUILDIN_DEF\(\s*(\w+)\s*,|^\s*BUILDIN_DEF2\(\s*\w+\s*,\s*"(\w+)"', re.M)
# An identifier not glued to a variable sigil (@ $ . ' #) on the left, not followed by $ (string variable)
# or by a word character.
TOKEN_RE = re.compile(r"(?<![\w@$.'#])([A-Za-z_]\w*)(?![\w$])")


def load_commands(script_cpp: Path) -> set:
    """Script command names from rAthena's buildin_func table."""
    names = {a or b for a, b in BUILDIN_RE.findall(script_cpp.read_text(encoding="utf-8", errors="replace"))}
    if not names:
        raise SystemExit(f"{script_cpp}: no BUILDIN_DEF entries found")
    return names


def script_files(rathena: Path, conf: str = ROOT_CONF) -> list:
    """NPC files the conf loads, following import: lines, in load order without repeats."""
    out, seen = [], set()

    def walk(rel):
        path = rathena / rel
        if rel in seen or not path.is_file():
            return
        seen.add(rel)
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            line = line.split("//", 1)[0].strip()
            key, _, val = line.partition(":")
            val = val.strip()
            if key.strip() == "import" and val:
                walk(val)
            elif key.strip() == "npc" and val and val not in seen:
                seen.add(val)
                if (rathena / val).is_file():
                    out.append(val)

    walk(conf)
    return out


def strip_code(text: str) -> str:
    """Comments removed and string literals emptied, newlines kept, so braces and words in them do not count."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if c == '"':
            out.append('""')
            i += 1
            while i < n and text[i] != '"':
                if text[i] == "\\":
                    i += 1
                elif text[i] == "\n":
                    out.append("\n")
                i += 1
            i += 1
        elif text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * text.count("\n", i, j))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def scripts_in(text: str):
    """(map, name, body) for every script with a body: placed NPCs, floating ones ("-") and functions."""
    code = strip_code(text)
    pos = 0
    for line in code.splitlines(keepends=True):
        start, pos = pos, pos + len(line)
        parts = line.split("\t")
        if len(parts) < 4 or not parts[1].strip().startswith("script"):
            continue
        brace = code.find("{", start + len("\t".join(parts[:3])))
        if brace < 0:
            continue
        depth, j = 0, brace
        while j < len(code):
            if code[j] == "{":
                depth += 1
            elif code[j] == "}":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        where = parts[0].strip()
        m = "function" if where == "function" else where.split(",")[0].strip().lower()
        yield m, parts[2].strip(), code[brace + 1:j]


def commands_in(body: str, commands: set) -> Counter:
    used = Counter()
    for m in TOKEN_RE.finditer(body):
        name = m.group(1)
        if name not in commands:
            continue
        rest = body[m.end():m.end() + 2].lstrip(" \t")
        if rest.startswith("=") and not rest.startswith("=="):
            continue   # an assignment to a variable that shares a command's name
        used[name] += 1
    return used


def census(rathena: Path, maps=None):
    commands = load_commands(rathena / "src/map/script.cpp")
    files = script_files(rathena)
    if not files:
        raise SystemExit(f"{rathena / ROOT_CONF}: no npc files found")
    scripts = []
    for rel in files:
        for m, name, body in scripts_in((rathena / rel).read_text(encoding="utf-8", errors="replace")):
            if maps is not None and m not in maps:
                continue
            scripts.append({"file": rel, "map": m, "name": name, "commands": commands_in(body, commands)})
    per_script = Counter()
    total = Counter()
    for s in scripts:
        per_script.update(s["commands"].keys())
        total.update(s["commands"])
    order = sorted(per_script, key=lambda c: (-per_script[c], c))
    rank = {c: i for i, c in enumerate(order)}
    # A script runs completely once every command it uses is implemented: it is complete at the row of its rarest one.
    complete_at = Counter(max((rank[c] for c in s["commands"]), default=-1) for s in scripts)
    rows, done = [], complete_at[-1]
    for i, c in enumerate(order):
        done += complete_at[i]
        rows.append({"command": c, "scripts": per_script[c], "uses": total[c], "complete": done})
    return {"files": len(files), "scripts": len(scripts), "without_commands": complete_at[-1], "commands": rows}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("rathena", type=Path)
    ap.add_argument("--maps", help="comma-separated map names; keep only scripts placed on them")
    ap.add_argument("--top", type=int, default=40, help="rows to print (default 40, 0 = all)")
    ap.add_argument("--json", type=Path, help="write the full result here")
    a = ap.parse_args(argv)
    maps = {m.strip().lower() for m in a.maps.split(",") if m.strip()} if a.maps else None
    r = census(a.rathena, maps)
    if a.json:
        a.json.write_text(json.dumps(r, indent=1) + "\n", encoding="utf-8")
    n = r["scripts"]
    print(f"{r['files']} npc files, {n} scripts, {len(r['commands'])} distinct commands, "
          f"{r['without_commands']} scripts use none")
    print(f"{'#':>3}  {'command':<22}{'scripts':>8}{'uses':>8}  complete")
    for i, row in enumerate(r["commands"][:a.top or None], 1):
        pct = 100.0 * row["complete"] / n if n else 0.0
        print(f"{i:>3}  {row['command']:<22}{row['scripts']:>8}{row['uses']:>8}  {row['complete']:>5} ({pct:.1f}%)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
