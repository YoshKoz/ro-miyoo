#!/usr/bin/env python3
"""Install the tested agent/supervisor; preserve user config, goal and state."""
from pathlib import Path
import argparse
import datetime as dt
import os
import shutil
import subprocess
import sys


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--target', default='~/ro-miyoo-agent-v2')
    args=ap.parse_args()
    source=Path(__file__).resolve().parent
    dest=Path(args.target).expanduser().resolve()
    if not (dest/'agent.py').is_file():
        ap.error(f'{dest}/agent.py missing; refusing to create a parallel installation')
    cmd=[sys.executable,'-m','unittest','discover','-s',str(source/'tests'),'-v']
    p=subprocess.run(cmd,cwd=source)
    if p.returncode:
        print('STOP: source tests failed; no installation',file=sys.stderr)
        return 2
    timestamp=dt.datetime.now(dt.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
    backup=dest/f'agent.py.backup-selfheal-{timestamp}'
    shutil.copy2(dest/'agent.py',backup)
    # Never overwrite an existing supervisor without first preserving it.
    if (dest/'supervisor.py').exists():
        shutil.copy2(dest/'supervisor.py',dest/f'supervisor.py.backup-{timestamp}')
    for name in ('agent.py','supervisor.py'):
        tmp=dest/f'.{name}.new-{timestamp}'
        shutil.copy2(source/name,tmp)
        os.replace(tmp,dest/name)
    print('INSTALLED:',dest/'agent.py',dest/'supervisor.py')
    print('BACKUP:',backup)
    print('PRESERVED: config.json, goals, worktrees, state and model tags')
    print('Do not run unsupervised: worktree commands are not an OS sandbox.')
    return 0

if __name__=='__main__':
    sys.exit(main())
