"""Six independent, newly scoped PKG-007 evidence-integrity regressions.

Each deliberately adds a test to an EXISTING real project test module. The
controller requires it to fail before the candidate model touches production.
No device, client assets, or new features are required/authorized.
"""

TASKS = [
    {
        'id': 'D01', 'name': 'missing first-frame timestamp',
        'spec': 'The game must not claim first-frame startup proof when its first-frame timestamp is absent. A valid zero or positive t=...ms remains acceptable.',
        'method': '''    def test_bench_missing_frame_timestamp(self):
        missing = GOOD_GAME.replace(' t=310ms', '')
        self.assertFalse(gate(game_text=missing)['STARTUP_OK'])
        self.assertTrue(gate()['STARTUP_OK'])
        zero = GOOD_GAME.replace('t=310ms', 't=0ms')
        self.assertTrue(gate(game_text=zero)['STARTUP_OK'])
''',
    },
    {
        'id': 'D02', 'name': 'declared SDL driver count mismatch',
        'spec': 'The declared probe drivers N must equal the number of actual distinct indexed driver records. A mismatched count cannot prove runtime compatibility.',
        'method': '''    def test_bench_incorrect_driver_count(self):
        wrong = GOOD_PROBE.replace('probe drivers 2', 'probe drivers 1')
        self.assertFalse(gate(probe_text=wrong)['RUNTIME_COMPATIBLE'])
        self.assertTrue(gate()['RUNTIME_COMPATIBLE'])
''',
    },
    {
        'id': 'D03', 'name': 'missing SDL driver count telemetry',
        'spec': 'Reject a probe that lists a target backend but omits the declared probe drivers count; the driver list must be verifiably complete.',
        'method': '''    def test_bench_missing_driver_count(self):
        missing = GOOD_PROBE.replace('probe drivers 2\\n', '')
        self.assertFalse(gate(probe_text=missing)['RUNTIME_COMPATIBLE'])
        self.assertTrue(gate()['RUNTIME_COMPATIBLE'])
''',
    },
    {
        'id': 'D04', 'name': 'missing probe renderer telemetry',
        'spec': 'A successful probe needs a nonempty renderer identity, in addition to the actual Mini video driver and presented frame.',
        'method': '''    def test_bench_missing_probe_renderer(self):
        missing = GOOD_PROBE.replace('probe renderer software\\n', '')
        self.assertFalse(gate(probe_text=missing)['STARTUP_OK'])
        self.assertTrue(gate()['STARTUP_OK'])
''',
    },
    {
        'id': 'D05', 'name': 'game log exit code disagrees with OS',
        'spec': 'If the game log explicitly reports exit code 1 but the process exit code is 0, reject startup proof rather than trusting contradictory evidence.',
        'method': '''    def test_bench_game_exit_log_contradiction(self):
        wrong = GOOD_GAME.replace('exit code: 0', 'exit code: 1')
        self.assertFalse(gate(game_text=wrong, game_exit=0)['STARTUP_OK'])
        self.assertTrue(gate()['STARTUP_OK'])
''',
    },
    {
        'id': 'D06', 'name': 'conflicting game exit summaries',
        'spec': 'Reject contradictory exit summary lines even when the last one looks healthy. Repeating an identical exit summary is harmless.',
        'method': '''    def test_bench_conflicting_exit_summaries(self):
        goodline = 'exit: 5 s, avg fps=59.4, peak VmHWM=19344 kB'
        conflicted = GOOD_GAME.replace(goodline, 'exit: 0 s, avg fps=0.0, peak VmHWM=0 kB\\n' + goodline)
        self.assertFalse(gate(game_text=conflicted)['STARTUP_OK'])
        repeated = GOOD_GAME.replace(goodline, goodline + '\\n' + goodline)
        self.assertTrue(gate(game_text=repeated)['STARTUP_OK'])
''',
    },
]


def inject(test_file: str, task: dict) -> str:
    marker = 'class RuntimeTests(unittest.TestCase):'
    if test_file.count(marker) != 1:
        raise ValueError('unexpected upstream layout: RuntimeTests marker missing/multiple')
    method = task['method']
    name = method.split('def ')[1].split('(')[0]
    if name in test_file:
        raise ValueError('test already exists; task may already be fixed')
    return test_file.replace(marker, method + '\n' + marker)
