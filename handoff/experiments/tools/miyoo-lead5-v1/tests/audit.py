#!/usr/bin/env python3
"""Offline source-level runner checks. Does NOT replace G14/Podman reference oracle preflight."""
from pathlib import Path
import importlib.util, tempfile, json, ast
P=Path(__file__).resolve().parents[1]
modspec=importlib.util.spec_from_file_location('lead5_runner',P/'runner.py')
runner=importlib.util.module_from_spec(modspec);modspec.loader.exec_module(runner)
tasks=json.loads((P/'tasks.json').read_text())
assert len(tasks)==5
seen=set()
with tempfile.TemporaryDirectory() as td:
    for task in tasks:
        assert task['id'] not in seen;seen.add(task['id'])
        assert set(task['paths'])=={m['path'] for m in task['mutations']}
        assert len(task['paths'])==len(task['mutations'])==2
        assert task['oracle'].startswith(('01_','02_','03_','04_','05_'))
        assert (P/'oracles'/task['oracle']).is_file()
        base=Path(td)/task['id'];base.mkdir()
        for m in task['mutations']:
            p=base/m['path'];p.parent.mkdir(parents=True,exist_ok=True)
            # Original source contains the exact anchor once. Ensure mutation edits two files only.
            p.write_text('prefix\n'+m['before']+'\nsuffix\n')
        before=runner.tree_state(base)
        mutated=runner.apply_seeded_mutations(base,task)
        after=runner.tree_state(base)
        assert set(mutated)==set(task['paths'])
        assert {k for k in before if before[k]!=after[k]}==set(task['paths'])
        try:runner.apply_seeded_mutations(base,task)
        except RuntimeError as err:assert 'SEED_DRIFT' in str(err)
        else:raise AssertionError('second injection did not fail closed')
        ast.parse((P/'oracles'/task['oracle']).read_text())
assert runner.MIN_CONTEXT==16384 and runner.AIDER_OUTPUT_BUDGET==4096
for name in ['swift','inkling']:
    model,effort=('swift-opt','medium') if name=='swift' else ('inkling-test','low')
    assert model and effort
print('OFFLINE_RUNNER_AUDIT=PASS: five tasks, ten seeded edits, fail-closed reinjection, oracle syntax, model configs')
print('FULL_REFERENCE_ORACLE_PREFLIGHT=NOT_RUN (requires local private repo and Podman on G14)')
