#!/usr/bin/env python3
"""Parse physical Miyoo Mini Plus / Onion hardware logs (log.txt + optional trace.jsonl)
into a structured memory, swap, page-cache, FPS and map-load report.

    python3 tools/ro_hw_telemetry.py <log.txt> [--trace trace.jsonl] [--json out.json]

Never claims physical device acceptance automatically; reports measured facts and budget headroom.
"""
from __future__ import annotations

import argparse
import json
import re
import statistics
import sys
from pathlib import Path

PERF_RE = re.compile(
    r"^perf t=(\d+)s fps=([0-9.]+) worst_frame=(\d+)ms VmRSS=(-?\d+) kB "
    r"VmHWM=(-?\d+) kB MemAvailable=(-?\d+) kB mons=(\d+)(?: map=(\S+) yaw=(\d+))?$"
)
SYSMEM_RE = re.compile(
    r"^sysmem t=(\d+)s VmRSS=(-?\d+) kB VmHWM=(-?\d+) kB VmSwap=(-?\d+) kB "
    r"MemFree=(-?\d+) kB MemAvailable=(-?\d+) kB Buffers=(-?\d+) kB Cached=(-?\d+) kB "
    r"SwapTotal=(-?\d+) kB SwapFree=(-?\d+) kB SwapUsed=(-?\d+) kB$"
)
SYSMEM_EXIT_RE = re.compile(
    r"^sysmem_exit VmRSS=(-?\d+) kB VmHWM=(-?\d+) kB VmSwap=(-?\d+) kB "
    r"MemAvailable=(-?\d+) kB Buffers=(-?\d+) kB Cached=(-?\d+) kB SwapUsed=(-?\d+) kB$"
)
MAPLOAD_RE = re.compile(
    r"^mapload kind=(initial|warp)(?: from=(\S+))? map=(\S+) total_ms=([0-9.]+) "
    r"core_ms=([0-9.]+) render_ms=([0-9.]+) VmRSS=(-?\d+) kB VmHWM=(-?\d+) kB "
    r"VmSwap=(-?\d+) kB MemAvailable=(-?\d+) kB Cached=(-?\d+) kB SwapUsed=(-?\d+) kB$"
)
EXIT_RE = re.compile(r"^exit: ([0-9.]+) s, avg fps=([0-9.]+), peak VmHWM=(-?\d+) kB$")
EXIT_CODE_RE = re.compile(r"^exit code: (\d+)$")
KV_MEM_RE = re.compile(r"^(MemTotal|MemFree|MemAvailable|Buffers|Cached|SwapTotal|SwapFree):\s+(\d+)\s+kB$")

RSS_LIMIT_KIB = 48 * 1024


def parse_log(log_text: str, trace_text: str | None = None) -> dict:
    perf_samples = []
    sysmem_samples = []
    maploads = []
    pre_mem = {}
    post_mem = {}
    in_post = False
    governor = None
    cpu_khz = None
    version_line = None
    exit_info = None
    exit_codes = []

    for raw in log_text.splitlines():
        line = raw.strip()
        if line == "=== post-exit meminfo ===":
            in_post = True
            continue
        if line.startswith("cpu governor:"):
            governor = line.split(":", 1)[1].strip()
            continue
        if line.startswith("cpu freq kHz:"):
            val = line.split(":", 1)[1].strip()
            cpu_khz = int(val) if val.isdigit() else None
            continue
        if line.startswith("ro-miyoo ") and " start:" in line:
            version_line = line
            continue
        m = KV_MEM_RE.match(line)
        if m:
            (post_mem if in_post else pre_mem)[m.group(1)] = int(m.group(2))
            continue
        m = PERF_RE.match(line)
        if m:
            perf_samples.append({
                "t_s": int(m.group(1)),
                "fps": float(m.group(2)),
                "worst_frame_ms": int(m.group(3)),
                "VmRSS_kB": int(m.group(4)),
                "VmHWM_kB": int(m.group(5)),
                "MemAvailable_kB": int(m.group(6)),
                "mons": int(m.group(7)),
                "map": m.group(8) or "",
                "yaw": int(m.group(9)) if m.group(9) is not None else None,
            })
            continue
        m = SYSMEM_RE.match(line)
        if m:
            sysmem_samples.append({
                "t_s": int(m.group(1)),
                "VmRSS_kB": int(m.group(2)),
                "VmHWM_kB": int(m.group(3)),
                "VmSwap_kB": int(m.group(4)),
                "MemFree_kB": int(m.group(5)),
                "MemAvailable_kB": int(m.group(6)),
                "Buffers_kB": int(m.group(7)),
                "Cached_kB": int(m.group(8)),
                "SwapTotal_kB": int(m.group(9)),
                "SwapFree_kB": int(m.group(10)),
                "SwapUsed_kB": int(m.group(11)),
            })
            continue
        m = SYSMEM_EXIT_RE.match(line)
        if m:
            sysmem_samples.append({
                "t_s": -1,
                "VmRSS_kB": int(m.group(1)),
                "VmHWM_kB": int(m.group(2)),
                "VmSwap_kB": int(m.group(3)),
                "MemFree_kB": -1,
                "MemAvailable_kB": int(m.group(4)),
                "Buffers_kB": int(m.group(5)),
                "Cached_kB": int(m.group(6)),
                "SwapTotal_kB": pre_mem.get("SwapTotal", -1),
                "SwapFree_kB": -1,
                "SwapUsed_kB": int(m.group(7)),
            })
            continue
        m = MAPLOAD_RE.match(line)
        if m:
            maploads.append({
                "kind": m.group(1),
                "from": m.group(2) or "",
                "map": m.group(3),
                "total_ms": float(m.group(4)),
                "core_ms": float(m.group(5)),
                "render_ms": float(m.group(6)),
                "VmRSS_kB": int(m.group(7)),
                "VmHWM_kB": int(m.group(8)),
                "VmSwap_kB": int(m.group(9)),
                "MemAvailable_kB": int(m.group(10)),
                "Cached_kB": int(m.group(11)),
                "SwapUsed_kB": int(m.group(12)),
            })
            continue
        m = EXIT_RE.match(line)
        if m:
            exit_info = {
                "duration_s": float(m.group(1)),
                "avg_fps": float(m.group(2)),
                "peak_VmHWM_kB": int(m.group(3)),
            }
            continue
        m = EXIT_CODE_RE.match(line)
        if m:
            exit_codes.append(int(m.group(1)))

    rss_vals = [x["VmRSS_kB"] for x in (*perf_samples, *sysmem_samples, *maploads) if x["VmRSS_kB"] >= 0]
    hwm_vals = [x["VmHWM_kB"] for x in (*perf_samples, *sysmem_samples, *maploads) if x["VmHWM_kB"] >= 0]
    if exit_info and exit_info["peak_VmHWM_kB"] >= 0:
        hwm_vals.append(exit_info["peak_VmHWM_kB"])
    avail_vals = [x["MemAvailable_kB"] for x in (*perf_samples, *sysmem_samples, *maploads) if x["MemAvailable_kB"] >= 0]
    if "MemAvailable" in pre_mem:
        avail_vals.append(pre_mem["MemAvailable"])
    cached_vals = [x["Cached_kB"] for x in (*sysmem_samples, *maploads) if x["Cached_kB"] >= 0]
    for d in (pre_mem, post_mem):
        if "Cached" in d:
            cached_vals.append(d["Cached"])
    vmswap_vals = [x["VmSwap_kB"] for x in (*sysmem_samples, *maploads) if x["VmSwap_kB"] >= 0]
    swap_used_vals = [x["SwapUsed_kB"] for x in (*sysmem_samples, *maploads) if x["SwapUsed_kB"] >= 0]
    pre_swap_used = (
        pre_mem["SwapTotal"] - pre_mem["SwapFree"]
        if "SwapTotal" in pre_mem and "SwapFree" in pre_mem
        else (swap_used_vals[0] if swap_used_vals else -1)
    )
    if post_mem.get("SwapTotal") is not None and post_mem.get("SwapFree") is not None:
        swap_used_vals.append(post_mem["SwapTotal"] - post_mem["SwapFree"])

    peak_rss = max(rss_vals) if rss_vals else -1
    peak_hwm = max(hwm_vals) if hwm_vals else -1
    min_avail = min(avail_vals) if avail_vals else -1
    max_vmswap = max(vmswap_vals) if vmswap_vals else -1
    max_swap_used = max(swap_used_vals) if swap_used_vals else -1
    swap_delta = (max_swap_used - pre_swap_used) if (max_swap_used >= 0 and pre_swap_used >= 0) else -1

    fps_vals = [s["fps"] for s in perf_samples]
    worst_vals = [s["worst_frame_ms"] for s in perf_samples]
    warp_loads = [m for m in maploads if m["kind"] == "warp"]
    all_load_ms = [m["total_ms"] for m in maploads]
    slowest_load = max(maploads, key=lambda m: m["total_ms"]) if maploads else None

    trace_events = 0
    invalid_trace_lines = 0
    visited_maps = sorted({m["map"] for m in maploads} | {s["map"] for s in perf_samples if s["map"]})
    yaws_seen = sorted({s["yaw"] for s in perf_samples if s["yaw"] is not None})
    if trace_text:
        for tl in trace_text.splitlines():
            tl = tl.strip()
            if not tl:
                continue
            try:
                obj = json.loads(tl)
            except json.JSONDecodeError:
                invalid_trace_lines += 1
                continue
            if not isinstance(obj, dict):
                invalid_trace_lines += 1
                continue
            trace_events += 1
            if isinstance(obj.get("map"), str) and obj["map"] and obj["map"] not in visited_maps:
                visited_maps.append(obj["map"])
            if type(obj.get("yaw")) is int and obj["yaw"] not in yaws_seen:
                yaws_seen.append(obj["yaw"])
        visited_maps.sort()
        yaws_seen.sort()

    return {
        "clean_exit": exit_codes == [0] and exit_info is not None,
        "exit_codes": exit_codes,
        "version_line": version_line,
        "cpu": {"governor": governor, "freq_kHz": cpu_khz},
        "memory_kB": {
            "MemTotal": pre_mem.get("MemTotal", -1),
            "peak_VmRSS": peak_rss,
            "peak_VmHWM": peak_hwm,
            "max_VmSwap": max_vmswap,
            "min_MemAvailable": min_avail,
            "min_Cached": min(cached_vals) if cached_vals else -1,
            "max_Cached": max(cached_vals) if cached_vals else -1,
            "pre_SwapUsed": pre_swap_used,
            "max_SwapUsed": max_swap_used,
            "swap_delta": swap_delta,
        },
        "fps": {
            "samples": len(perf_samples),
            "avg_fps": exit_info["avg_fps"] if exit_info else (round(statistics.mean(fps_vals), 1) if fps_vals else 0.0),
            "min_sample_fps": min(fps_vals) if fps_vals else 0.0,
            "max_worst_frame_ms": max(worst_vals) if worst_vals else 0,
            "duration_s": exit_info["duration_s"] if exit_info else 0.0,
        },
        "map_loads": {
            "total_count": len(maploads),
            "warp_count": len(warp_loads),
            "median_ms": round(statistics.median(all_load_ms), 1) if all_load_ms else 0.0,
            "max_ms": round(max(all_load_ms), 1) if all_load_ms else 0.0,
            "slowest": slowest_load,
            "events": maploads,
        },
        "coverage": {
            "visited_maps": visited_maps,
            "yaws_seen": yaws_seen,
            "trace_events": trace_events,
            "invalid_trace_lines": invalid_trace_lines,
        },
        "rss_budget": {
            "limit_kB": RSS_LIMIT_KIB,
            "peak_below_limit": peak_hwm < RSS_LIMIT_KIB if peak_hwm >= 0 else None,
        },
    }


def format_report(summary: dict) -> str:
    m = summary["memory_kB"]
    f = summary["fps"]
    ml = summary["map_loads"]
    peak_below_limit = summary["rss_budget"]["peak_below_limit"]
    rss_status = "unavailable" if peak_below_limit is None else ("below" if peak_below_limit else "at or above")
    lines = [
        "=== RO-MIYOO HARDWARE TELEMETRY SUMMARY ===",
        f"Clean exit       : {summary['clean_exit']} (codes={summary['exit_codes']})",
        f"CPU              : governor={summary['cpu']['governor'] or '?'} freq={summary['cpu']['freq_kHz'] or '?'} kHz",
        f"Duration & FPS   : {f['duration_s']:.0f}s | avg={f['avg_fps']:.1f} fps | min(sample)={f['min_sample_fps']:.1f} fps | worst_frame={f['max_worst_frame_ms']} ms",
        f"Process Memory   : peak VmRSS={m['peak_VmRSS']} kB ({m['peak_VmRSS']/1024.0:.2f} MiB) | peak VmHWM={m['peak_VmHWM']} kB ({m['peak_VmHWM']/1024.0:.2f} MiB) | VmSwap={m['max_VmSwap']} kB",
        f"System & Cache   : MemTotal={m['MemTotal']} kB | min MemAvailable={m['min_MemAvailable']} kB | page-cache Cached={m['min_Cached']}..{m['max_Cached']} kB",
        f"Swap Activity    : pre={m['pre_SwapUsed']} kB -> max={m['max_SwapUsed']} kB (delta={m['swap_delta']} kB)",
        f"Map Load Timing  : {ml['total_count']} loads ({ml['warp_count']} warps) | median={ml['median_ms']:.1f} ms | max={ml['max_ms']:.1f} ms"
        + (f" ({ml['slowest']['map']} @ {ml['slowest']['total_ms']:.1f} ms)" if ml["slowest"] else ""),
        f"Visited Maps ({len(summary['coverage']['visited_maps'])}): {', '.join(summary['coverage']['visited_maps']) or '-'}",
        f"48 MiB RSS limit : peak measurement {rss_status}",
    ]
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("log", type=Path, help="Path to Miyoo App/ROMiyoo/log.txt")
    ap.add_argument("--trace", type=Path, help="Optional path to App/ROMiyoo/trace.jsonl")
    ap.add_argument("--json", type=Path, help="Write full structured summary JSON to this path")
    args = ap.parse_args(argv)

    log_txt = args.log.read_text(encoding="utf-8", errors="replace")
    trace_txt = args.trace.read_text(encoding="utf-8", errors="replace") if args.trace and args.trace.is_file() else None
    summary = parse_log(log_txt, trace_txt)
    if args.json:
        args.json.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(format_report(summary))
    return 0 if summary["clean_exit"] else 1


if __name__ == "__main__":
    sys.exit(main())
