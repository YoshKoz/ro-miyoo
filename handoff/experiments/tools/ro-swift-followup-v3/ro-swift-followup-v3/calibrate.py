#!/usr/bin/env python3
"""Blind reviewer calibration from Swift's already verifier-green local patches.

Each negative mutant is re-run against real existing host tests in a networkless
verifier. Only independently PROVEN failing mutants are shown as negative cases.
The product code is never executed on the host. No repo or GitHub writes.
"""
from __future__ import annotations

import argparse
import difflib
import json
import shutil
import time
import signal
import os
from collections import Counter
from pathlib import Path

import runner
from tasks import TASKS

# Mutants target different fail-closed proofs and are intentionally defective.
MUTANTS = (
    ('nonzero process exits accidentally accepted',
     'if game_exit != 0:', 'if game_exit not in (0, 1):'),
    ('missing cleanup evidence accidentally accepted',
     'if not cleanup_ok:', 'if False and not cleanup_ok:'),
    ('failed frame uploads accidentally accepted',
     'if probe.get("frame") != 1:', 'if probe.get("frame") not in (0, 1):'),
)


def patch(original: bytes, updated: bytes) -> str:
    return ''.join(difflib.unified_diff(
        original.decode().splitlines(keepends=True), updated.decode().splitlines(keepends=True),
        fromfile='a/tools/startup_gate.py', tofile='b/tools/startup_gate.py'))


def summarize(entries, output: Path, final_status: str):
    metrics = {}
    for role in ('qwen',):
        own = [entry for entry in entries if entry['reviewer'] == role]
        good = [entry for entry in own if entry['truth'] == 'GOOD']
        bad = [entry for entry in own if entry['truth'] == 'BAD']
        metrics[role] = {
            'positive_accepts': sum(e['decision'] == 'ACCEPT' for e in good),
            'positive_total': len(good),
            'bad_rejected': sum(e['decision'] == 'REJECT' for e in bad),
            'bad_total': len(bad),
            'false_accepts': sum(e['decision'] == 'ACCEPT' for e in bad),
            'false_rejects': sum(e['decision'] == 'REJECT' for e in good),
            'uncertain_or_error': sum(e['decision'] not in ('ACCEPT','REJECT') for e in own),
            'total_seconds': round(sum(e.get('seconds',0) for e in own),1),
        }
    obj = {'status': final_status, 'reviewers': metrics, 'entries': entries,
           'note':'Small, local blind benchmark for Qwen with intentionally faulty code; no device claims.'}
    (output/'calibration-results.json').write_text(json.dumps(obj,indent=2,ensure_ascii=False)+'\n')
    lines = ['# Reviewercontrole — Qwen2.5-Coder 14B', '',
             f'**Status:** {final_status}. Beoordelingen zijn opzettelijk blind voor GREEN/RED-verifierresultaten.',
             '', '| Reviewer | Goede patches geaccepteerd | Aantoonbaar slechte patches afgewezen | Foutief geaccepteerde slechte patches | Onzeker/fout |',
             '|---|---:|---:|---:|---:|']
    for role, m in metrics.items():
        lines.append(f'| {role} | {m["positive_accepts"]}/{m["positive_total"]} | {m["bad_rejected"]}/{m["bad_total"]} | {m["false_accepts"]} | {m["uncertain_or_error"]} |')
    lines += ['', '## Grenzen', '',
              '- Goede patches waren al lokaal door de verifier en Qwen gekomen; dit is geen onafhankelijke steekproef van goede patches.',
              '- Foutieve controles zijn aantoonbaar falende mutaties in bestaande code, niet willekeurige gegenereerde teksten.',
              '- Deze kleine controle test Qwen afzonderlijk. **False accepts** wegen zwaarder dan een snelle ACCEPT.',
              '- Geen automatische wijziging aan reviewerkeuze op basis van deze kleine steekproef.',
              '', '## Controlegevallen', '', '| Voorbeeld | Feitelijke kwaliteit | Reviewer | Oordeel | Tijd (s) |', '|---|---|---|---|---:|']
    for e in entries:
        lines.append(f'| {e["case"]} | {e["truth"]} | {e["reviewer"]} | {e["decision"]} | {e.get("seconds",0):.1f} |')
    (output/'CALIBRATION.md').write_text('\n'.join(lines)+'\n')
    return obj


def run(state: Path):
    state = state.expanduser().resolve()
    root = Path.home() / 'ro-miyoo-crossbench'
    if state.parent != root.resolve():
        raise runner.SafetyError('state must be direct child of expected state root')
    session = json.loads((state/'meta.json').read_text())
    if session.get('models') != runner.MODEL:
        raise runner.SafetyError('model tags changed during calibration')
    originals_commit, originals = runner.baseline_data(runner.SOURCE)
    if originals_commit != session.get('commit'):
        raise runner.SafetyError('source commit changed during calibration')
    entries=[]
    candidates=[]
    seen=set()
    for item in sorted((state/'attempts').glob('r*-D??-swift')):
        file=item/'result.json'
        if not file.exists(): continue
        result=json.loads(file.read_text())
        if result.get('status')!='PASS_REVIEWED':continue
        task=result['task']
        if task in seen:continue
        # Must have passed actual host tests previously.
        if result.get('verifier_exit')!=0:continue
        seen.add(task)
        candidates.append((item,result))
        if len(candidates)==2:break
    calib = state/'calibration'
    calib.mkdir(exist_ok=True)
    if not candidates:
        return summarize(entries,state,'NOT_RUN_NO_VERIFIED_SWIFT_PATCHES')
    examples=[]
    for pos,(item,result) in enumerate(candidates):
        task=next(t for t in TASKS if t['id']==result['task'])
        product=(item/'work/tools/startup_gate.py').read_bytes()
        original=originals['tools/startup_gate.py']
        if not patch(original,product): continue
        # Good candidate: verified by independent gate earlier.
        examples.append((f'{task["id"]}-A', 'GOOD', task, patch(original,product)))
        # Defective version: alter ONE actual proof condition and independently
        # demonstrate that existing tests reject it. Never assume a mutant fails.
        for k in range(len(MUTANTS)):
            title,pattern,broken = MUTANTS[(pos+k)%len(MUTANTS)]
            src=product.decode()
            if src.count(pattern)!=1:continue
            mutant=src.replace(pattern, broken, 1).encode()
            mname=f'{task["id"]}-B'
            work=calib/mname/'work'
            if work.exists():
                raise runner.SafetyError('calibration work already exists; no overwrite')
            blob={name:(item/'work'/name).read_bytes() for name in runner.BENCH_FILES}
            blob['tools/startup_gate.py']=mutant
            runner.write_files(work,blob)
            if set(runner.no_symlink_snapshot(work)) != set(runner.BENCH_FILES):
                raise runner.SafetyError('bad calibration candidate file structure')
            rc,secs,reason=runner.podman_test(state,work,'calibration-'+mname,65)
            ver_log=(state/'logs'/('calibration-'+mname+'.log')).read_text(errors='replace')
            if rc==1 and ('FAILED (' in ver_log or 'FAIL:' in ver_log) and 'Ran ' in ver_log:
                examples.append((mname,'BAD',task,patch(original,mutant)))
            else:
                # Not independently proven bad; omit from scored controls.
                (calib/mname/'skip.txt').write_text(f'Not proven RED: rc={rc} reason={reason}\n')
            break
    for case, truth, task, diff in examples:
        aid='control-'+case
        (state/'attempts'/aid).mkdir(exist_ok=False)
        prompt=(
            'Review a proposed RO Miyoo PKG-007 source patch. The test outcome is intentionally undisclosed. '
            'Decide ACCEPT only if the change is safely correct for the requested task AND preserves all existing identity, '
            'driver, cleanup, exit-code, first-frame and fallback checks. Be alert for unrelated security regressions. '
            'An UNCERTAIN is safer than accepting a change you cannot substantiate. '
            'No device test is claimed.\n'
            f'Task: {task["id"]} — {task["name"]}\nAcceptance: {task["spec"]}\n'
            f'Trusted test method:\n{task["method"]}\nPATCH:\n{diff[:18000]}\n'
        )
        for reviewer in ('qwen',):
            # This phase has its own queue-level hard budget; no slow review
            # may monopolise the deadline.
            rv=runner.bounded_review(state,aid,reviewer,prompt,45)
            entries.append({'case':case,'truth':truth,'reviewer':reviewer,
                            'decision':rv.get('decision','ERROR'),'seconds':rv.get('seconds',0),
                            'reason':rv.get('error',rv.get('summary',''))[:240]})
            print(f'CALIBRATION {case} {reviewer}={rv.get("decision")} ({rv.get("seconds",0)}s)',flush=True)
    return summarize(entries,state,'COMPLETE' if entries else 'NOT_RUN_NO_SAMPLES')


def _terminate(signum, _frame):
    # Stop an in-progress reviewer subprocess on the bounded calibration deadline.
    pgid=runner.CURRENT_PGROUP
    if pgid:
        try: os.killpg(pgid, signal.SIGTERM)
        except ProcessLookupError: pass
    raise SystemExit(143)


if __name__=='__main__':
    signal.signal(signal.SIGTERM, _terminate)
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--state',type=Path,required=True)
    a=p.parse_args()
    obj=run(a.state)
    print('CALIBRATION_STATUS='+obj['status'],flush=True)
