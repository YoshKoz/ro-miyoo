#!/usr/bin/env python3
"""Host yaw matrix: run every (map, yaw) cell in its own ro_host process and report what it produced.

One cell is one single-process `build/ro_host` invocation with SDL's dummy video and audio drivers,
so no two cells compete for the CPU and a cell's numbers belong to that cell alone. Per cell this
records the steady-state `draw` split (clear/ground/shadow/sprite/hud/text), `cells/frame`,
`sprites/frame`, the process peak `VmHWM` and one 640x480 PPM frame at that camera step.

What a PASS here means, and what it does not:

| Claim | Produced by this tool | Means |
| --- | --- | --- |
| The renderer ran at that camera step | exit code 0, a `prof` window, a shot line | the host process executed and produced counters |
| The frame is mechanically healthy | PPM size, non-black ratio, magenta key leaks, colour count | the buffer is not empty, blank or key-coloured; it says nothing about whether the map *looks* right |
| The art is correct | a human or vision review of the frames | NOT_RUN by this tool |
| Device performance | a run on the Miyoo itself | NOT_RUN by this tool; host numbers are never Cortex-A7 claims |

An unapproved map set is not a matrix verdict about the world either: report `asset_set` next to
every number. `config/assets.lock.json` owns which set is accepted.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

YAW_STEPS = 16

PERF_RE = re.compile(
    r"^perf t=(\d+)s fps=([0-9.]+) worst_frame=(\d+)ms VmRSS=(-?\d+) kB "
    r"VmHWM=(-?\d+) kB MemAvailable=(-?\d+) kB mons=(\d+)(?: map=(\S+) yaw=(\d+))?$"
)
PROF_RE = re.compile(
    r"^prof t=\d+s ms/frame: tick=([0-9.]+) draw=([0-9.]+) "
    r"\(clear=([0-9.]+) ground=([0-9.]+) shadow=([0-9.]+) sprite=([0-9.]+) "
    r"hud=([0-9.]+) text=([0-9.]+)\) copy=([0-9.]+) present=([0-9.]+) \| "
    r"busy_max=([0-9.]+)ms busy>16\.7ms=(\d+)/(\d+) ticks/frame=([0-9.]+) "
    r"text_renders=(\d+) cells/frame=([0-9.]+) sprites/frame=([0-9.]+) ground_submits/frame=([0-9.]+)$"
)
# Optional: emitted by the telemetry package, absent on a build without it.
MAPLOAD_RE = re.compile(r"^mapload kind=initial map=(\S+) total_ms=([0-9.]+)")
EXIT_RE = re.compile(r"^exit: [0-9.]+ s, avg fps=([0-9.]+), peak VmHWM=(-?\d+) kB$")

BAD_DIAG_PATTERNS = (
    "no ground mesh",
    "missing or size mismatch",
    "missing or corrupt",
    "Segmentation fault",
    "AddressSanitizer",
    "runtime error:",
)


def inspect_ppm(ppm_path: Path) -> dict:
    """Mechanical frame health. Never a statement about visual correctness."""
    b = ppm_path.read_bytes()
    m = re.match(rb"^P6\n(\d+) (\d+)\n255\n", b)
    if not m:
        raise ValueError(f"invalid PPM header in {ppm_path}")
    w, h = int(m.group(1)), int(m.group(2))
    px = memoryview(b)[m.end():]
    expected = w * h * 3
    if len(px) != expected:
        raise ValueError(f"truncated PPM {ppm_path}: got {len(px)}, want {expected}")
    sha = hashlib.sha256(px).hexdigest()
    # Stride-sample pixels (every 7th pixel, 43,886 samples across 640x480) plus an exact key scan.
    non_black = 0
    key_leaks = 0
    colors = set()
    step = 3 * 7
    sampled = 0
    for off in range(0, expected, step):
        r, g, bl = px[off], px[off + 1], px[off + 2]
        sampled += 1
        if r > 8 or g > 8 or bl > 8:
            non_black += 1
        if r == 255 and g == 0 and bl == 255:
            key_leaks += 1
        if len(colors) < 2048:
            colors.add((r >> 3, g >> 3, bl >> 3))
    non_black_pct = round(100.0 * non_black / max(1, sampled), 2)
    return {
        "width": w,
        "height": h,
        "sha256": sha,
        "non_black_pct": non_black_pct,
        "quantized_colors": len(colors),
        "key_leaks_sampled": key_leaks,
        "visual_ok": (w == 640 and h == 480 and non_black_pct >= 5.0 and len(colors) >= 16 and key_leaks == 0),
    }


def parse_cell_log(text: str) -> dict:
    """Split one cell's stdout+stderr into counters, diagnostics and the shot line."""
    perfs, profs = [], []
    mapload_ms = None
    exit_hwm = None
    bad_lines = []
    shot_ok = False

    for raw in text.splitlines():
        line = raw.strip()
        if any(pat in line for pat in BAD_DIAG_PATTERNS):
            bad_lines.append(line)
        if line.startswith("shot ") and line.endswith(": ok"):
            shot_ok = True
        mp = PERF_RE.match(line)
        if mp:
            perfs.append({
                "fps": float(mp.group(2)),
                "worst_frame_ms": int(mp.group(3)),
                "VmRSS_kB": int(mp.group(4)),
                "VmHWM_kB": int(mp.group(5)),
                "mons": int(mp.group(7)),
                "yaw": int(mp.group(9)) if mp.group(9) is not None else 0,
            })
            continue
        mr = PROF_RE.match(line)
        if mr:
            profs.append({
                "tick_ms": float(mr.group(1)),
                "draw_ms": float(mr.group(2)),
                "clear_ms": float(mr.group(3)),
                "ground_ms": float(mr.group(4)),
                "shadow_ms": float(mr.group(5)),
                "sprite_ms": float(mr.group(6)),
                "hud_ms": float(mr.group(7)),
                "text_ms": float(mr.group(8)),
                "copy_ms": float(mr.group(9)),
                "busy_max_ms": float(mr.group(11)),
                "frames": int(mr.group(13)),
                "cells_per_frame": float(mr.group(16)),
                "sprites_per_frame": float(mr.group(17)),
            })
            continue
        mm = MAPLOAD_RE.match(line)
        if mm:
            mapload_ms = float(mm.group(2))
            continue
        me = EXIT_RE.match(line)
        if me:
            exit_hwm = int(me.group(2))

    # Prefer the steady-state window (last window with >= 10 frames, else the last one).
    steady_prof = next((p for p in reversed(profs) if p["frames"] >= 10), profs[-1] if profs else None)
    hwm_candidates = [p["VmHWM_kB"] for p in perfs if p["VmHWM_kB"] >= 0]
    if exit_hwm is not None and exit_hwm >= 0:
        hwm_candidates.append(exit_hwm)
    rss_candidates = [p["VmRSS_kB"] for p in perfs if p["VmRSS_kB"] >= 0]

    return {
        "prof": steady_prof,
        "perf_windows": len(perfs),
        "peak_VmHWM_kB": max(hwm_candidates) if hwm_candidates else -1,
        "peak_VmRSS_kB": max(rss_candidates) if rss_candidates else -1,
        "mons": perfs[-1]["mons"] if perfs else 0,
        "mapload_ms": mapload_ms,
        "shot_ok": shot_ok,
        "bad_diagnostics": bad_lines,
    }


def asset_set_status(assets: Path, repo_root: Path) -> dict:
    """Which map set this run measured. An absent or BLOCKED lock is reported, never assumed away."""
    lock_path = repo_root / "config" / "assets.lock.json"
    out = {"assets_dir": str(assets), "lock": "ABSENT", "id": None, "note": None}
    try:
        lock = json.loads(lock_path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        out["note"] = "no readable config/assets.lock.json: this set is not an accepted asset set"
        return out
    out["lock"] = str(lock.get("status", "UNKNOWN"))
    setinfo = lock.get("assetSet") or {}
    out["id"] = setinfo.get("id")
    if out["lock"] != "ACCEPTED":
        out["note"] = "the lock does not accept this or any set; a matrix PASS is not a world-acceptance PASS"
    return out


def summarize_matrix(cells: list[dict], yaws_expected: int = YAW_STEPS) -> dict:
    by_map: dict[str, list[dict]] = {}
    for c in cells:
        by_map.setdefault(c["map"], []).append(c)

    map_summaries = []
    for mname, rows in sorted(by_map.items()):
        draws = [r["draw_ms"] for r in rows]
        grounds = [r["ground_ms"] for r in rows]
        sprites = [r["sprite_ms"] for r in rows]
        hwms = [r["peak_VmHWM_kB"] for r in rows]
        loads = [r["mapload_ms"] for r in rows if r["mapload_ms"] is not None]
        hashes = {r["frame_sha256"] for r in rows if r.get("frame_sha256")}
        worst_yaw_row = max(rows, key=lambda r: r["draw_ms"])
        all_ok = (
            len(rows) == yaws_expected
            and all(r["ok"] for r in rows)
            and (len(hashes) >= min(4, yaws_expected) if yaws_expected > 1 else len(hashes) == 1)
        )
        map_summaries.append({
            "map": mname,
            "runs": len(rows),
            "ok": all_ok,
            "unique_yaw_frames": len(hashes),
            "mons": rows[0]["mons"],
            "mean_draw_ms": round(statistics.mean(draws), 3),
            "max_draw_ms": round(max(draws), 3),
            "worst_yaw": worst_yaw_row["yaw"],
            "mean_ground_ms": round(statistics.mean(grounds), 3),
            "mean_sprite_ms": round(statistics.mean(sprites), 3),
            "mean_cells_per_frame": round(statistics.mean(r["cells_per_frame"] for r in rows), 1),
            "mean_sprites_per_frame": round(statistics.mean(r["sprites_per_frame"] for r in rows), 1),
            "peak_VmHWM_kB": max(hwms),
            "peak_VmHWM_MiB": round(max(hwms) / 1024.0, 2),
            # Per-map load timing needs the telemetry build; absent means NOT_RUN, not zero.
            "median_mapload_ms": round(statistics.median(loads), 1) if loads else None,
            "min_non_black_pct": min(r["non_black_pct"] for r in rows),
        })

    top5_draw = sorted(map_summaries, key=lambda m: (m["max_draw_ms"], m["mean_draw_ms"]), reverse=True)[:5]
    top5_rss = sorted(map_summaries, key=lambda m: m["peak_VmHWM_kB"], reverse=True)[:5]
    passed_cells = sum(1 for c in cells if c["ok"])

    return {
        "claims": {
            "host_renderer_executed": "PASS" if cells and passed_cells == len(cells) else "PARTIAL",
            "frame_mechanical_health": "PASS" if cells and passed_cells == len(cells) else "PARTIAL",
            "map_load_timing": "NOT_RUN" if all(c["mapload_ms"] is None for c in cells) else "PASS",
            "pixel_and_art_review": "NOT_RUN",
            "miyoo_physical_hardware": "NOT_RUN",
        },
        "environment": {
            "platform": "host_sdl_dummy",
            "note": "Host software-render numbers only; never extrapolate directly to Cortex-A7 FPS or Miyoo RAM.",
        },
        "totals": {
            "maps": len(map_summaries),
            "yaws_per_map": yaws_expected,
            "total_runs": len(cells),
            "passed_runs": passed_cells,
            "failed_runs": len(cells) - passed_cells,
            "all_passed": passed_cells == len(cells) and all(m["ok"] for m in map_summaries),
            "overall_max_draw_ms": max((m["max_draw_ms"] for m in map_summaries), default=0.0),
            "overall_peak_VmHWM_kB": max((m["peak_VmHWM_kB"] for m in map_summaries), default=0),
            "unique_frames": len({c["frame_sha256"] for c in cells if c.get("frame_sha256")}),
        },
        "top5_by_draw_ms": top5_draw,
        "top5_by_peak_rss": top5_rss,
        "maps": map_summaries,
        "cells": cells,
    }


def format_markdown(summary: dict, asset_set: dict | None = None) -> str:
    t = summary["totals"]
    c = summary["claims"]
    asset_set = asset_set or {}
    lines = [
        "# Host yaw render matrix",
        "",
        "- **Environment**: host, `SDL_VIDEODRIVER=dummy`, one process per cell",
        f"- **Asset set**: `{asset_set.get('assets_dir', '-')}` lock `{asset_set.get('lock', '-')}`"
        + (f" — {asset_set['note']}" if asset_set.get("note") else ""),
        f"- **Coverage**: {t['maps']} maps x {t['yaws_per_map']} camera steps = "
        f"**{t['passed_runs']}/{t['total_runs']} cells PASS**",
        f"- **Host peak `draw`**: {t['overall_max_draw_ms']:.3f} ms/frame, host peak `VmHWM` "
        f"{t['overall_peak_VmHWM_kB']} kB",
        "",
        "## Claims in this report",
        "",
        "| Claim | Status |",
        "| --- | --- |",
    ]
    for name, status in c.items():
        lines.append(f"| {name.replace('_', ' ')} | `{status}` |")
    lines += [
        "",
        f"Map load timing: `{c['map_load_timing']}` (per-map `mapload` lines only exist on a telemetry build).",
        "",
        "## Heaviest maps by host `draw`",
        "",
        "| # | Map | Max `draw` (yaw) | Mean `draw` | `ground` | `sprite` | Sprites/f | Cells/f | Host peak `VmHWM` |",
        "|---:|---|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for idx, m in enumerate(summary["top5_by_draw_ms"], 1):
        lines.append(
            f"| {idx} | `{m['map']}` | **{m['max_draw_ms']:.3f} ms** (yaw {m['worst_yaw']}) | "
            f"{m['mean_draw_ms']:.3f} ms | {m['mean_ground_ms']:.3f} | {m['mean_sprite_ms']:.3f} | "
            f"{m['mean_sprites_per_frame']:.1f} | {m['mean_cells_per_frame']:.0f} | {m['peak_VmHWM_kB']} kB |"
        )
    lines += [
        "",
        "## Heaviest maps by host peak `VmHWM`",
        "",
        "| # | Map | Host peak `VmHWM` | Mean `draw` | Max `draw` | Monsters | Unique yaw frames |",
        "|---:|---|---:|---:|---:|---:|---:|",
    ]
    for idx, m in enumerate(summary["top5_by_peak_rss"], 1):
        lines.append(
            f"| {idx} | `{m['map']}` | **{m['peak_VmHWM_kB']} kB** ({m['peak_VmHWM_MiB']:.2f} MiB) | "
            f"{m['mean_draw_ms']:.3f} ms | {m['max_draw_ms']:.3f} ms | {m['mons']} | "
            f"{m['unique_yaw_frames']}/{t['yaws_per_map']} |"
        )
    lines += [
        "",
        f"## All {t['maps']} maps, {t['yaws_per_map']} camera steps each",
        "",
        "| Map | Runs | Status | Mean `draw` | Max `draw` (yaw) | Host `VmHWM` (MiB) | `mapload` med (ms) | Sprites/f | Unique frames |",
        "|---|---:|---|---:|---:|---:|---:|---:|---:|",
    ]
    for m in summary["maps"]:
        load = f"{m['median_mapload_ms']:.1f}" if m["median_mapload_ms"] is not None else "n/a"
        lines.append(
            f"| `{m['map']}` | {m['runs']} | {'PASS' if m['ok'] else 'FAIL'} | {m['mean_draw_ms']:.3f} | "
            f"{m['max_draw_ms']:.3f} ({m['worst_yaw']}) | {m['peak_VmHWM_MiB']:.2f} | {load} | "
            f"{m['mean_sprites_per_frame']:.1f} | {m['unique_yaw_frames']}/{t['yaws_per_map']} |"
        )
    return "\n".join(lines) + "\n"


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    ap.add_argument("--bin", type=Path, default=Path("build/ro_host"))
    ap.add_argument("--assets", type=Path, required=True)
    ap.add_argument("--maps", nargs="*", help="Subset of map names (default: every .rmap in assets/maps)")
    ap.add_argument("--yaws", type=int, default=YAW_STEPS, help=f"Camera steps 0..N-1 (default: {YAW_STEPS})")
    ap.add_argument("--perf-ms", type=int, default=90, help="Perf window in ms (default: 90)")
    ap.add_argument("--run-ms", type=int, default=200, help="Run length in ms, above the perf window (default: 200)")
    ap.add_argument("--shots-dir", type=Path, help="Optional directory for representative frames")
    ap.add_argument("--json", type=Path, help="Write the JSON report here")
    ap.add_argument("--md", type=Path, help="Write the Markdown report here")
    args = ap.parse_args(argv)

    if not args.bin.is_file():
        print(f"ro_yaw_matrix: {args.bin} not built: NOT RUN", file=sys.stderr)
        return 77
    maps_dir = args.assets / "maps"
    if not maps_dir.is_dir():
        print(f"ro_yaw_matrix: {maps_dir} missing: NOT RUN", file=sys.stderr)
        return 77
    if args.run_ms <= args.perf_ms:
        print("ro_yaw_matrix: --run-ms must exceed --perf-ms, or no window closes: NOT RUN", file=sys.stderr)
        return 77

    map_names = sorted(args.maps) if args.maps else sorted(p.stem for p in maps_dir.glob("*.rmap"))
    if not map_names:
        print(f"ro_yaw_matrix: no .rmap files in {maps_dir}: NOT RUN", file=sys.stderr)
        return 77
    missing = [m for m in map_names if not (maps_dir / f"{m}.rmap").is_file()]
    if missing:
        print(f"ro_yaw_matrix: not in the set: {', '.join(missing)}: NOT RUN", file=sys.stderr)
        return 77

    env = {**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
    if args.shots_dir:
        args.shots_dir.mkdir(parents=True, exist_ok=True)
    repo_root = Path(__file__).resolve().parent.parent
    asset_set = asset_set_status(args.assets, repo_root)

    cells = []
    with tempfile.TemporaryDirectory(prefix="ro_yaw_mtx_") as td:
        td_path = Path(td)
        save_p = td_path / "slot.dat"
        ppm_p = td_path / "frame.ppm"
        ttfs = sorted((args.assets / "fonts").glob("*.ttf")) if (args.assets / "fonts").is_dir() else []
        font_p = ttfs[0] if ttfs else (args.assets / "fonts/ro_font.ttf")

        for m_idx, mname in enumerate(map_names, 1):
            rmap = maps_dir / f"{mname}.rmap"
            for yaw in range(args.yaws):
                save_p.unlink(missing_ok=True)
                ppm_p.unlink(missing_ok=True)
                cmd = [
                    str(args.bin),
                    "--map", str(rmap),
                    "--assets", str(args.assets),
                    "--save-path", str(save_p),
                    "--new",
                    "--no-perf",
                    "--yaw", str(yaw),
                    "--perf-ms", str(args.perf_ms),
                    "--run-ms", str(args.run_ms),
                    "--shot", str(ppm_p),
                ]
                if font_p.is_file():
                    cmd += ["--font", str(font_p)]
                try:
                    proc = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=60)
                    rc, combined = proc.returncode, proc.stdout + "\n" + proc.stderr
                except subprocess.TimeoutExpired as exc:
                    # A hung cell is a failed cell, never a silent pass: keep whatever it printed.
                    rc = -1
                    timed_out_out = ""
                    if isinstance(exc.stdout, str):
                        timed_out_out = exc.stdout
                    combined = f"{timed_out_out}\ncell timed out\n"
                if rc == 0 and ppm_p.is_file():
                    ppm_info = inspect_ppm(ppm_p)
                else:
                    ppm_info = {"sha256": "", "non_black_pct": 0.0, "quantized_colors": 0,
                                "key_leaks_sampled": -1, "visual_ok": False}
                if args.shots_dir and yaw in (0, 4, 8, 12) and ppm_p.is_file():
                    (args.shots_dir / f"{mname}_yaw{yaw:02d}.ppm").write_bytes(ppm_p.read_bytes())

                parsed = parse_cell_log(combined)
                prof = parsed["prof"] or {}
                cell_ok = (
                    rc == 0
                    and parsed["prof"] is not None
                    and parsed["shot_ok"]
                    and not parsed["bad_diagnostics"]
                    and ppm_info["visual_ok"]
                    and parsed["peak_VmHWM_kB"] > 0
                )
                cells.append({
                    "map": mname,
                    "yaw": yaw,
                    "ok": cell_ok,
                    "exit_code": rc,
                    "draw_ms": prof.get("draw_ms", 0.0),
                    "tick_ms": prof.get("tick_ms", 0.0),
                    "ground_ms": prof.get("ground_ms", 0.0),
                    "shadow_ms": prof.get("shadow_ms", 0.0),
                    "sprite_ms": prof.get("sprite_ms", 0.0),
                    "hud_ms": prof.get("hud_ms", 0.0),
                    "text_ms": prof.get("text_ms", 0.0),
                    "busy_max_ms": prof.get("busy_max_ms", 0.0),
                    "frames": prof.get("frames", 0),
                    "cells_per_frame": prof.get("cells_per_frame", 0.0),
                    "sprites_per_frame": prof.get("sprites_per_frame", 0.0),
                    "peak_VmRSS_kB": parsed["peak_VmRSS_kB"],
                    "peak_VmHWM_kB": parsed["peak_VmHWM_kB"],
                    "mapload_ms": parsed["mapload_ms"],
                    "mons": parsed["mons"],
                    "frame_sha256": ppm_info["sha256"],
                    "non_black_pct": ppm_info["non_black_pct"],
                    "quantized_colors": ppm_info["quantized_colors"],
                    "key_leaks_sampled": ppm_info["key_leaks_sampled"],
                    "bad_diagnostics": parsed["bad_diagnostics"],
                })
            rows = cells[-args.yaws:]
            print(f"[{m_idx:2d}/{len(map_names):2d}] {mname:14s}: {sum(c['ok'] for c in rows)}/{args.yaws} ok | "
                  f"max_draw={max(c['draw_ms'] for c in rows):.3f}ms | "
                  f"peak_HWM={max(c['peak_VmHWM_kB'] for c in rows)} kB", flush=True)

    summary = summarize_matrix(cells, yaws_expected=args.yaws)
    summary["asset_set"] = asset_set
    md = format_markdown(summary, asset_set)
    if args.json:
        args.json.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    if args.md:
        args.md.write_text(md, encoding="utf-8")
    print("\n" + md)
    return 0 if summary["totals"]["all_passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
