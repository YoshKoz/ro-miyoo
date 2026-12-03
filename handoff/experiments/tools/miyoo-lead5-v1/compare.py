#!/usr/bin/env python3
"""Read only benchmark results and show task scores/timing; no superiority claims."""
from pathlib import Path
import json,sys
root=Path.home()/'miyoo-lead5-runs'
found={}
for p in sorted(root.glob('*/results.json'), key=lambda p:p.stat().st_mtime,reverse=True):
    try:
        r=json.loads(p.read_text())
    except (OSError,ValueError):continue
    name=r.get('lead')
    if name not in ('swift','inkling') or not r.get('complete') or name in found:continue
    found[name]=(p.parent,r)
if set(found)!={'swift','inkling'}:
    print('Vergelijking nog niet compleet:')
    for name in ('swift','inkling'):
        print(f'  {name}:', 'COMPLETE' if name in found else 'nog geen complete run')
    sys.exit(2)
ids=[t['id'] for t in found['swift'][1]['tasks']]
assert ids==[t['id'] for t in found['inkling'][1]['tasks']],'TASK_ORDER_MISMATCH'
print('# RO-Miyoo Lead AI 5-case comparison\n')
print('| Task | Swift | Inkling | Swift s | Inkling s |')
print('|---|---|---|---:|---:|')
for i in range(len(ids)):
    s=found['swift'][1]['tasks'][i];k=found['inkling'][1]['tasks'][i]
    print(f'| {ids[i]} | {s["result"]} | {k["result"]} | {s["elapsed"]:.1f} | {k["elapsed"]:.1f} |')
print()
for model in ('swift','inkling'):
    p,r=found[model]
    passed=sum(t['result']=='PASS' for t in r['tasks'])
    total=sum(t['elapsed'] for t in r['tasks'])
    print(f'{model}: PASS={passed}/{len(r["tasks"])}; task seconds={total:.1f}; report={p/"RESULTS.md"}')
print('Note: oracle results show functional correctness, not independently reviewed code quality.')
