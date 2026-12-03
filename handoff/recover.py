#!/usr/bin/env python3
"""Restore a recorded source tree into a new directory using the archived patches."""

import argparse
import csv
import os
import subprocess
import tempfile
from pathlib import Path


ARCHIVE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('revision', help='Recorded commit SHA or an unambiguous prefix')
    parser.add_argument('destination', type=Path, help='New directory for restored files')
    parser.add_argument('--repo', type=Path, default=ARCHIVE.parent, help='Git checkout containing the baseline')
    args = parser.parse_args()
    destination = args.destination.resolve()
    if destination.exists():
        parser.error(f'destination already exists: {destination}')

    with (ARCHIVE / 'commits.tsv').open(newline='', encoding='utf-8') as file:
        commits = {row['commit']: row for row in csv.DictReader(file, delimiter='\t')}
    matches = [sha for sha in commits if sha.startswith(args.revision)]
    if len(matches) != 1:
        parser.error('specify an unambiguous commit from commits.tsv')

    revision = matches[0]
    chain = []
    while revision in commits:
        row = commits[revision]
        payload = row['archive_or_upstream_sha']
        if payload.startswith('patches/'):
            chain.append(ARCHIVE / payload)
            revision = row['parents_first_parent_first'].split()[0]
            continue
        if row['disposition'] == 'equivalent upstream source patch':
            parser.error(f'{revision} has an equivalent change in {payload}; exact history requires the original Git object')
        break

    repo = subprocess.run(
        ['git', '-C', str(args.repo), 'rev-parse', '--path-format=absolute', '--git-path', 'objects'],
        check=True, text=True, capture_output=True,
    ).stdout.strip()
    with tempfile.TemporaryDirectory(prefix='ro-g14-restore-') as scratch:
        git_dir = Path(scratch) / 'git'
        subprocess.run(['git', 'init', '--quiet', '--bare', str(git_dir)], check=True)
        env = os.environ | {'GIT_DIR': str(git_dir), 'GIT_ALTERNATE_OBJECT_DIRECTORIES': repo}
        baseline = subprocess.run(['git', 'cat-file', '-e', f'{revision}^{{tree}}'], env=env, capture_output=True)
        if baseline.returncode:
            parser.error(f'baseline {revision} is missing from {args.repo}; fetch the recorded upstream object first')
        subprocess.run(['git', 'read-tree', revision], env=env, check=True)
        for patch in reversed(chain):
            subprocess.run(['git', 'apply', '--cached', '--whitespace=nowarn', str(patch)], env=env, check=True)
        tree = subprocess.run(['git', 'write-tree'], env=env, check=True, text=True, capture_output=True).stdout.strip()
        destination.mkdir(parents=True)
        subprocess.run(
            ['git', 'checkout-index', '--all'], cwd=destination,
            env=env | {'GIT_WORK_TREE': str(destination)}, check=True,
        )
        print(f'{matches[0]} restored from {revision} using {len(chain)} patches')
        print(f'Tree {tree} at {destination}')


if __name__ == '__main__':
    main()
