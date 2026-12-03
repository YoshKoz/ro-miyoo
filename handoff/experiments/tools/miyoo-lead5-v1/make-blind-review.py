#!/usr/bin/env python3
"""Local only: anonymize Swift/Inkling patches for a separate, independent reviewer.

This never uploads code. Mapping remains private outside ZIP.
"""
from pathlib import Path
import json, tempfile, zipfile, shutil, secrets, datetime, sys
root=Path.home()/'miyoo-lead5-runs'
found={}
for p in sorted(root.glob('*/results.json'),key=lambda p:p.stat().st_mtime,reverse=True):
    try:r=json.loads(p.read_text())
    except (OSError,ValueError):continue
    if r.get('lead') in ('swift','inkling') and r.get('complete') and r['lead'] not in found:
        found[r['lead']]=(p.parent,r)
if set(found)!={'swift','inkling'}:
    raise SystemExit('Missing complete Swift or Inkling run: first finish both benchmarks.')
a=found['swift'][1]['tasks'];b=found['inkling'][1]['tasks']
if [x['id'] for x in a]!=[x['id'] for x in b]:
    raise SystemExit('Mismatched task order: refusing to compare')
now=datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%d-%H%M%SZ')
out=root/f'blind-review-{now}.zip'
mapfile=root/f'PRIVATE-review-key-{now}.json'
key={'metadata':'PRIVATE: do NOT send to reviewer before their verdict','tasks':{}}
rubric='''# Blind review — RO-Miyoo Lead AI 5-case benchmark

Both candidates received the same five pairs of injected regressions on the same
pinned repository snapshot. Review the submitted A/B diffs *without* knowing
which model wrote which candidate. These are synthetic seeded bugs, not PRs.

For each candidate independently assess:
- functional behavior beyond explicit oracle cases and whether both regressions were addressed;
- side effects, bypasses, unexpected edits or new safety risks;
- clarity, maintainability, minimal C99/Python-compatible changes;
- code coverage gaps and reviewer concerns;
- robustness against varied inputs. Give brief concrete evidence.

Give one score per candidate (0-5) for correctness and maintainability and
an overall pair preference A/B/TIE with rationale. A missing patch means there
was no scoped, reviewable candidate for that task. Do not claim hardware checks.
Do not fetch hidden oracle sources or the private mapping key.
'''
with zipfile.ZipFile(out,'x',compression=zipfile.ZIP_DEFLATED) as z:
    z.writestr('REVIEW_RUBRIC.md',rubric)
    for i,task in enumerate(a):
        taskid=task['id'];choose='swift' if secrets.randbelow(2) else 'inkling'
        assign={'A':choose,'B':'inkling' if choose=='swift' else 'swift'}
        key['tasks'][taskid]=assign
        for label,model in assign.items():
            target=found[model][0]/taskid/'candidate-vs-original.patch'
            if target.is_file():
                content=target.read_bytes()
            else:
                content=b'NO_REVIEWABLE_DIFF (model did not generate a two-file candidate)\n'
            z.writestr('cases/'+taskid+'/'+label+'.patch',content)
mapfile.write_text(json.dumps(key,indent=2)+'\n')
mapfile.chmod(0o600)
print('REVIEW_ZIP='+str(out))
print('PRIVATE_REVIEW_MAPPING='+str(mapfile))
print('The mapping file contains model names; do not share with the blind reviewer until assessment is final.')
