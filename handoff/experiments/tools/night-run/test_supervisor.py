"""Contract tests for the service logic, without live models or a systemd user bus."""
import contextlib
from configparser import ConfigParser
import difflib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import supervisor
import worker

REPO = Path(__file__).resolve().parents[2]


def empty_state():
    return {"active": None, "interruptions": {}, "tasks": {}, "escalations": [], "phase3": None}


class ServiceTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)

    def test_deadlines(self):
        second = supervisor.CUTOFF - supervisor.DRAIN
        self.assertEqual(supervisor.phase_at(supervisor.DRAIN - second), "local")
        self.assertEqual(supervisor.phase_at(supervisor.DRAIN), "drain")
        self.assertEqual(supervisor.phase_at(supervisor.CUTOFF), "codex")

    def test_unit_pins_worktree_and_watchdog(self):
        config = ConfigParser(interpolation=None)
        config.read(supervisor.HERE / "ro-miyoo-night.service")
        service = config["Service"]
        self.assertEqual(service["WorkingDirectory"], "%h/projects/ro-miyoo-night-20261130")
        self.assertEqual(service["ExecStart"], "/bin/bash " + service["WorkingDirectory"] + "/tools/night-run/start.sh")
        self.assertEqual(service["Type"], "notify")
        self.assertEqual(service["NotifyAccess"], "main")
        self.assertEqual(service["WatchdogSec"], "45s")
        self.assertEqual(service["Restart"], "on-failure")
        self.assertEqual(service["KillMode"], "control-group")

    def test_continues_after_failure_and_after_restart(self):
        state = empty_state()
        tasks = supervisor.load_queue(self.root)
        results = iter(("BLOCKED", "PASS"))

        def complete(root, status, task, phase, seconds, stop_at):
            status["tasks"][task["id"]] = {"status": next(results)}
            supervisor.record(root, status)

        with patch.object(supervisor, "run_task", side_effect=complete):
            self.assertEqual(supervisor.run_service(self.root, state, smoke=True), 1)
        persisted = supervisor.read_json(self.root / "state.json")
        self.assertEqual(list(persisted["tasks"]), ["startup-swift-inkling", "startup-next-task"])
        self.assertIsNone(supervisor.select_task(tasks, persisted, "local"))

    def test_adopts_completed_checkpoint_without_rerunning(self):
        state = empty_state()
        folder = self.root / "run"
        folder.mkdir()
        state["active"] = {"id": "test", "folder": str(folder)}
        worker.write_json(folder / "result.json", {"status": "PASS"})
        supervisor.recover(state)
        self.assertEqual(state["tasks"]["test"]["status"], "PASS")
        self.assertIsNone(state["active"])

    def test_interruption_never_repeats_an_unknown_model_attempt(self):
        state = empty_state()
        state["active"] = {"id": "test", "folder": str(self.root / "run")}
        supervisor.recover(state)
        self.assertEqual(state["tasks"]["test"]["status"], "BLOCKED")
        self.assertIsNone(supervisor.select_task([{"id": "test", "phase": "local"}], state, "local"))

    def test_escalation_limit_and_dedup_survive_reload(self):
        state = empty_state()
        for number in range(4):
            self.assertIsNotNone(supervisor.reserve_escalation(state, "task", str(number)))
            supervisor.record(self.root, state)
            state = supervisor.read_json(self.root / "state.json")
            self.assertIsNone(supervisor.reserve_escalation(state, "other-task", str(number)))
        self.assertIsNone(supervisor.reserve_escalation(state, "other-task", "new"))

    def test_process_timeout_targets_only_launched_group(self):
        output = self.root / "timeout.log"
        rc = supervisor.monitor(
            [sys.executable, "-c", "import time; time.sleep(20)"],
            self.root, output, .1, self.root, "test", "timeout",
        )
        self.assertEqual(rc, 124)
        self.assertEqual(supervisor.read_json(self.root / "heartbeat.json")["task"], "timeout")

    def test_cutoff_invokes_separate_codex_and_passes_checkpoint(self):
        directory = self.root / "bin"
        directory.mkdir()
        executable = directory / "codex"
        executable.write_text(
            "#!/bin/sh\n"
            "printf '%s\\n' \"$@\" > \"$CODEX_TEST_ARGS\"\n"
            "echo '{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\",\"text\":\"RO_MIYOO_PHASE3_OK\"}}'\n"
            "echo '{\"type\":\"turn.completed\"}'\n"
        )
        executable.chmod(0o700)
        arguments = self.root / "args.txt"
        state = empty_state()
        state["tasks"]["prior"] = {"status": "PASS"}

        def stop_after_start(*_):
            supervisor.stop()

        with patch.dict(os.environ, {"PATH": f"{directory}:{os.environ['PATH']}",
                                     "CODEX_TEST_ARGS": str(arguments)}), \
             patch.object(supervisor, "REPO", REPO), \
             patch.object(supervisor, "now", return_value=supervisor.CUTOFF), \
             patch.object(supervisor, "issue_inventory", side_effect=stop_after_start), \
             patch.object(supervisor.time, "sleep", return_value=None):
            try:
                self.assertEqual(supervisor.run_service(self.root, state), 0)
            finally:
                supervisor.STOP = False
        args = arguments.read_text()
        self.assertIn("RO_MIYOO_PHASE3_OK", args)
        self.assertIn('"prior": "PASS"', args)
        self.assertIn("shell_tool", args)
        self.assertIn("unified_exec", args)
        self.assertEqual(supervisor.read_json(self.root / "state.json")["phase3"]["status"], "PASS")

    def test_no_pass_on_cli_error_or_plain_stdout(self):
        self.assertFalse(supervisor.codex_available("RO_MIYOO_PHASE3_OK\n"))
        self.assertFalse(supervisor.codex_available('{"type":"turn.completed"}', "RO_MIYOO_PHASE3_OK"))
        self.assertTrue(supervisor.rate_block('{"code":"insufficient_quota"}'))

    def test_planner_admits_narrow_job_and_never_uses_reserved_issue(self):
        state = empty_state()
        worker.write_json(self.root / "issue-inventory-status.json", {"status": "PASS"})
        worker.write_json(self.root / "OPEN_ISSUES.json", [
            {"number": 216, "title": "crash", "assignees": []},
            {"number": 321, "title": "warp regression", "assignees": []},
        ])
        log = self.root / "plan.jsonl"
        decision = {"files": ["tools/mapcheck.py"], "test": "tools/test_mapcheck_reachability.py",
                    "red_marker": "FAIL: test_return", "goal": "Restore a failing return check"}
        log.write_text(json.dumps({"item": {"type": "agent_message", "text": json.dumps(decision)}}))
        with patch.object(supervisor, "issue_details", return_value={"title": "warp regression"}) as details, \
             patch.object(supervisor, "REPO", REPO), \
             patch.object(supervisor, "codex_launch", return_value={"status": "PASS", "log": str(log)}):
            supervisor.plan_one_issue(self.root, state, [])
        details.assert_called_once_with(321)
        planned = supervisor.load_queue(self.root)[-1]
        self.assertEqual(planned["id"], "issue-321")
        self.assertEqual(planned["test"], decision["test"])

    def test_models_use_real_red_green_fixture_with_stub_inference(self):
        task = supervisor.load_queue(self.root)[0]
        path = task["files"][0]
        original = subprocess.check_output(["git", "show", f"HEAD:{path}"], cwd=REPO, text=True)
        broken = original.replace("    maps = catalog.get('maps')", "    maps = {}")
        diff = "".join(difflib.unified_diff(broken.splitlines(True), original.splitlines(True),
                                            f"a/{path}", f"b/{path}"))
        called = []

        def use_fixture(run, work, label, command, **_):
            call = subprocess.run(command.split(), cwd=work, text=True, capture_output=True, timeout=15)
            called.append((label, call.returncode))
            return call.returncode == 0, call.returncode, call.stdout + call.stderr

        def fake_chat(payload, **_):
            role = payload["model"]
            called.append(role)
            content = diff if role == "swift-opt" else json.dumps({"verdict": "APPROVE", "findings": []})
            return {"choices": [{"message": {"content": content}}]}

        fake_atlas = SimpleNamespace(
            chat=fake_chat,
            in_podman=use_fixture,
            reviewer_negative_control=lambda _: called.append("negative-control"),
        )
        with patch.dict(sys.modules, {"runner": fake_atlas}), \
             patch.object(worker, "model", return_value=contextlib.nullcontext()), \
             contextlib.redirect_stdout(io.StringIO()):
            result = worker.task_cycle(REPO, task, self.root)
        self.assertEqual(result["status"], "PASS", (result, called))
        self.assertEqual(called, [("clean-baseline", 0), ("red", 1), "swift-opt",
                                  ("candidate-1", 0), "negative-control", "inkling-test", ("green-1", 0)])
        self.assertEqual(worker.git(self.root / "source", "diff"), b"")

    def test_outside_scope_candidate_rejected(self):
        work = self.root / "git"
        worker.snapshot(REPO, work)
        change = "--- /dev/null\n+++ b/tools/test_outside.py\n@@ -0,0 +1 @@\n+print(1)\n"
        with self.assertRaises(ValueError):
            worker.apply_candidate(work, change, ["tools/atlas_graph.py"])
        self.assertFalse((work / "tools/test_outside.py").exists())


if __name__ == "__main__":
    unittest.main()
