#!/usr/bin/env python3
"""Unit tests for tools/ro_hw_telemetry.py using synthetic logs."""
import json
import tempfile
import unittest
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ro_hw_telemetry as hw


SAMPLE_LOG_48 = """\
=== Wed Dec  2 10:00:00 UTC 2026 ===
cpu governor: performance
cpu freq kHz: 1200000
MemTotal:         124500 kB
MemFree:           58000 kB
MemAvailable:      92000 kB
Buffers:            2100 kB
Cached:            31000 kB
SwapTotal:         65532 kB
SwapFree:          65000 kB
ro-miyoo aeeb2f1 start: map=assets/maps/prontera.rmap assets=assets MemAvailable=91800 kB
map prontera 312x392, 0 monsters, 12 warps, bgm 08
init done: VmRSS=18400 kB
mapload kind=initial map=prontera total_ms=142.5 core_ms=31.2 render_ms=111.3 VmRSS=29400 kB VmHWM=30100 kB VmSwap=0 kB MemAvailable=78500 kB Cached=38200 kB SwapUsed=532 kB
perf t=10s fps=59.8 worst_frame=19ms VmRSS=34200 kB VmHWM=35800 kB MemAvailable=71200 kB mons=0 map=prontera yaw=2
prof t=10s ms/frame: tick=0.40 draw=8.20 (clear=0.20 ground=3.10 shadow=0.30 sprite=3.80 hud=0.40 text=0.40) copy=1.10 present=0.50 | busy_max=14.2ms busy>16.7ms=0/598 ticks/frame=0.67 text_renders=4 cells/frame=420 sprites/frame=28.0 ground_submits/frame=1.0
sysmem t=10s VmRSS=34200 kB VmHWM=35800 kB VmSwap=0 kB MemFree=29100 kB MemAvailable=71200 kB Buffers=2200 kB Cached=41500 kB SwapTotal=65532 kB SwapFree=65000 kB SwapUsed=532 kB
mapload kind=warp from=prontera map=prt_fild08 total_ms=96.4 core_ms=18.0 render_ms=78.4 VmRSS=38900 kB VmHWM=41200 kB VmSwap=0 kB MemAvailable=66400 kB Cached=44100 kB SwapUsed=532 kB
perf t=20s fps=58.5 worst_frame=24ms VmRSS=40100 kB VmHWM=42600 kB MemAvailable=64800 kB mons=140 map=prt_fild08 yaw=4
sysmem t=20s VmRSS=40100 kB VmHWM=42600 kB VmSwap=0 kB MemFree=21000 kB MemAvailable=64800 kB Buffers=2200 kB Cached=45200 kB SwapTotal=65532 kB SwapFree=64980 kB SwapUsed=552 kB
exit: 24 s, avg fps=59.1, peak VmHWM=42600 kB
sysmem_exit VmRSS=40100 kB VmHWM=42600 kB VmSwap=0 kB MemAvailable=64800 kB Buffers=2200 kB Cached=45200 kB SwapUsed=552 kB
=== post-exit meminfo ===
MemTotal:         124500 kB
MemFree:           59200 kB
MemAvailable:      96100 kB
Buffers:            2200 kB
Cached:            45200 kB
SwapTotal:         65532 kB
SwapFree:          64980 kB
exit code: 0
"""


class TestHwTelemetry(unittest.TestCase):
    def test_parses_48_mib_clean_session(self):
        trace = '{"t":1,"kind":"start","map":"prontera","yaw":0}\n{"t":12,"kind":"warp","map":"prt_fild08","yaw":6}\n'
        s = hw.parse_log(SAMPLE_LOG_48, trace)
        self.assertTrue(s["clean_exit"])
        self.assertEqual(s["cpu"]["governor"], "performance")
        self.assertEqual(s["cpu"]["freq_kHz"], 1200000)
        self.assertEqual(s["memory_kB"]["peak_VmRSS"], 40100)
        self.assertEqual(s["memory_kB"]["peak_VmHWM"], 42600)
        self.assertEqual(s["memory_kB"]["max_VmSwap"], 0)
        self.assertEqual(s["memory_kB"]["min_MemAvailable"], 64800)
        self.assertEqual(s["memory_kB"]["min_Cached"], 31000)
        self.assertEqual(s["memory_kB"]["max_Cached"], 45200)
        self.assertEqual(s["memory_kB"]["swap_delta"], 20)
        self.assertEqual(s["map_loads"]["total_count"], 2)
        self.assertEqual(s["map_loads"]["warp_count"], 1)
        self.assertAlmostEqual(s["map_loads"]["max_ms"], 142.5)
        self.assertTrue(s["rss_budget"]["peak_below_limit"])
        self.assertIn(6, s["coverage"]["yaws_seen"])

    def test_rejects_peak_at_limit_and_reports_missing_measurement(self):
        at_limit = SAMPLE_LOG_48.replace("42600", "49152")
        self.assertFalse(hw.parse_log(at_limit)["rss_budget"]["peak_below_limit"])
        self.assertIsNone(hw.parse_log("")["rss_budget"]["peak_below_limit"])

    def test_reports_swap_and_non_zero_exit_separately(self):
        bad = SAMPLE_LOG_48.replace("VmSwap=0 kB", "VmSwap=4096 kB").replace("exit code: 0", "exit code: 137")
        s = hw.parse_log(bad)
        self.assertFalse(s["clean_exit"])
        self.assertEqual(s["memory_kB"]["max_VmSwap"], 4096)

    def test_truncated_trace_preserves_previous_event(self):
        s = hw.parse_log(SAMPLE_LOG_48, '{"yaw":8}\n{"yaw":')
        self.assertIn(8, s["coverage"]["yaws_seen"])
        self.assertEqual(s["coverage"]["trace_events"], 1)
        self.assertEqual(s["coverage"]["invalid_trace_lines"], 1)

    def test_cli_writes_json_and_report(self):
        with tempfile.TemporaryDirectory() as td:
            lp = Path(td) / "log.txt"
            jp = Path(td) / "out.json"
            lp.write_text(SAMPLE_LOG_48, encoding="utf-8")
            rc = hw.main([str(lp), "--json", str(jp)])
            self.assertEqual(rc, 0)
            data = json.loads(jp.read_text(encoding="utf-8"))
            self.assertTrue(data["rss_budget"]["peak_below_limit"])


if __name__ == "__main__":
    unittest.main()
