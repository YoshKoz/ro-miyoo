"""Trusted, limited PKG-007 runtime telemetry regressions.

Each deliberately adds a test to an EXISTING real project test module. The
controller requires it to fail before the candidate model touches production.
"""

TASKS = [
    {
        'id': 'C01', 'name': 'conflicting current drivers',
        'spec': 'Reject contradictory probe current lines even if the last line says mini. Identical repetitions remain accepted.',
        'method': '''    def test_bench_conflicting_current(self):
        for seq in ('probe current dummy\\nprobe current mini',
                    'probe current mini\\nprobe current dummy'):
            with self.subTest(seq=seq):
                result = gate(probe_text=GOOD_PROBE.replace('probe current mini', seq))
                self.assertFalse(result['STARTUP_OK'], result['reasons'])
        repeated = GOOD_PROBE.replace('probe current mini', 'probe current mini\\nprobe current mini')
        self.assertTrue(gate(probe_text=repeated)['STARTUP_OK'])
''',
    },
    {
        'id': 'C02', 'name': 'conflicting SDL versions',
        'spec': 'Reject contradictory probe version telemetry, including an invalid older version followed by the pinned version. Repeated identical version remains accepted.',
        'method': '''    def test_bench_conflicting_version(self):
        probe = GOOD_PROBE.replace('probe version 2.0.20', 'probe version 2.0.18\\nprobe version 2.0.20')
        self.assertFalse(gate(probe_text=probe)['RUNTIME_COMPATIBLE'])
        repeat = GOOD_PROBE.replace('probe version 2.0.20', 'probe version 2.0.20\\nprobe version 2.0.20')
        self.assertTrue(gate(probe_text=repeat)['RUNTIME_COMPATIBLE'])
''',
    },
    {
        'id': 'C03', 'name': 'conflicting first probe frame',
        'spec': 'Reject telemetry that reports first probe frame=0 and later frame=1. Identical good repetitions are accepted.',
        'method': '''    def test_bench_conflicting_probe_frame(self):
        probe = GOOD_PROBE.replace('probe frame 1', 'probe frame 0\\nprobe frame 1')
        self.assertFalse(gate(probe_text=probe)['STARTUP_OK'])
        repeat = GOOD_PROBE.replace('probe frame 1', 'probe frame 1\\nprobe frame 1')
        self.assertTrue(gate(probe_text=repeat)['STARTUP_OK'])
''',
    },
    {
        'id': 'C04', 'name': 'conflicting presentation status',
        'spec': 'Reject probe ok=0 followed by ok=1. Duplicated identical successful status may pass.',
        'method': '''    def test_bench_conflicting_probe_ok(self):
        probe = GOOD_PROBE.replace('probe ok 1', 'probe ok 0\\nprobe ok 1')
        self.assertFalse(gate(probe_text=probe)['STARTUP_OK'])
        repeat = GOOD_PROBE.replace('probe ok 1', 'probe ok 1\\nprobe ok 1')
        self.assertTrue(gate(probe_text=repeat)['STARTUP_OK'])
''',
    },
    {
        'id': 'C05', 'name': 'conflicting driver indexes',
        'spec': 'Reject a contradictory probe driver index, where a missing target backend is disguised by a second, conflicting line for the same index.',
        'method': '''    def test_bench_conflicting_probe_index(self):
        probe = GOOD_PROBE.replace('probe driver 0 mini', 'probe driver 0 dummy\\nprobe driver 0 mini')
        self.assertFalse(gate(probe_text=probe)['RUNTIME_COMPATIBLE'])
        repeat = GOOD_PROBE.replace('probe driver 0 mini', 'probe driver 0 mini\\nprobe driver 0 mini')
        self.assertTrue(gate(probe_text=repeat)['RUNTIME_COMPATIBLE'])
''',
    },
    {
        'id': 'C06', 'name': 'contradictory game first frames',
        'spec': 'Reject game logs with an unsuccessful first-frame report followed by a successful one. Identical repeated valid reports are allowed.',
        'method': '''    def test_bench_conflicting_game_first_frame(self):
        game = GOOD_GAME.replace('first frame: present=1 driver=mini t=310ms',
            'first frame: present=0 driver=dummy t=10ms\\nfirst frame: present=1 driver=mini t=310ms')
        self.assertFalse(gate(game_text=game)['STARTUP_OK'])
        repeat = GOOD_GAME.replace('first frame: present=1 driver=mini t=310ms',
            'first frame: present=1 driver=mini t=310ms\\nfirst frame: present=1 driver=mini t=310ms')
        self.assertTrue(gate(game_text=repeat)['STARTUP_OK'])
''',
    },
]


def inject(test_file: str, task: dict) -> str:
    marker = 'class RuntimeTests(unittest.TestCase):'
    if test_file.count(marker) != 1:
        raise ValueError('unexpected upstream layout: RuntimeTests marker missing/multiple')
    method = task['method']
    if method.split('def ')[1].split('(')[0] in test_file:
        raise ValueError('test already exists; task may already be fixed')
    return test_file.replace(marker, method + '\n' + marker)
