#!/usr/bin/env python3
"""Read-only export of the original crossbench to one ChatGPT-readable report.

Does not contact ChatGPT, Ollama or GitHub. Does not read client assets. Can
produce a partial report if a failed original run has no final summary.
"""
from __future__ import annotations

import argparse
import json
import sqlite3
import statistics
from collections import Counter, defaultdict
from pathlib import Path


def as_num(v):
    try:
        return float(v)
    except (ValueError, TypeError):
        return 0.0


def load_json(path, default=None):
    try:
        return json.loads(path.read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return default


def summarize(old: Path, output: Path):
    root = Path.home() / 'ro-miyoo-crossbench'
    old = old.expanduser().resolve()
    if old.parent != root.resolve():
        raise ValueError('refusing source outside expected crossbench state directory')
    if output.exists():
        raise FileExistsError('refusing overwrite of earlier report')
    meta = load_json(old / 'meta.json', {})
    if not isinstance(meta, dict) or not meta.get('commit'):
        raise ValueError('missing or malformed original session metadata')
    summary = load_json(old / 'summary.json')
    incomplete = not isinstance(summary, dict)
    if incomplete:
        # A failed run can leave an intact SQLite journal without summary.json.
        rows = []
        db_path = old / 'progress.sqlite'
        if db_path.is_file():
            uri = 'file:' + str(db_path) + '?mode=ro'
            with sqlite3.connect(uri, uri=True, timeout=3) as db:
                for r in db.execute('SELECT id, round, task, coder, status, seconds FROM trials ORDER BY round, task, coder'):
                    rows.append(dict(zip(('id', 'round', 'task', 'coder', 'status', 'seconds'), r)))
        summary = {'session': meta, 'elapsed_minutes': None,
                   'outcome': 'INCOMPLETE_NO_FINAL_SUMMARY', 'trials': rows,
                   'by_model': {}}
    rows = summary.get('trials', [])
    if not isinstance(rows, list):
        raise ValueError('invalid trial list')
    reviews = defaultdict(Counter)
    reviews_tasks = defaultdict(set)
    task_outcomes = defaultdict(Counter)
    times = defaultdict(list)
    verified = Counter()
    accepted = Counter()
    samples = []
    for r in rows:
        if not isinstance(r, dict):
            continue
        ident = str(r.get('id', ''))
        model = str(r.get('coder', '?'))
        task = str(r.get('task', '?'))
        status = str(r.get('status', '?'))
        task_outcomes[model][(task, status)] += 1
        times[model].append(as_num(r.get('seconds')))
        if status == 'PASS_REVIEWED':
            accepted[model] += 1
        rp = old / 'attempts' / ident / 'result.json'
        # Strict ID patterns prevent untrusted trial ids from becoming paths.
        if not ident.startswith('r') or any(c not in 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_' for c in ident):
            continue
        obj = load_json(rp, {})
        if not isinstance(obj, dict):
            continue
        if obj.get('verifier_exit') == 0:
            verified[model] += 1
        for rv in obj.get('reviews', []):
            if not isinstance(rv, dict):
                continue
            who = str(rv.get('reviewer', '?'))
            decision = str(rv.get('decision', 'ERROR'))
            reviews[who][decision] += 1
            reviews_tasks[who].add(task)
        if status in ('PASS_REVIEWED', 'REVIEW_REJECT', 'NEEDS_REVIEW') and len(samples) < 12:
            samples.append({'id': ident, 'coder': model, 'task': task, 'status': status,
                            'review': [str(rv.get('reviewer')) + '=' + str(rv.get('decision'))
                                       for rv in obj.get('reviews', []) if isinstance(rv, dict)]})
    lines = [
        '# RO Miyoo — overzicht oorspronkelijke Qwen/Swift/DeepSeek-crossbench', '',
        f'- **Broncommit:** `{meta.get("commit", "onbekend")}`',
        f'- **Afloopstatus:** `{summary.get("outcome", "UNKNOWN")}`',
        f'- **Looptijd volgens bron:** {summary.get("elapsed_minutes", "niet beschikbaar")} minuten',
        f'- **Totaal voltooide pogingen:** {len(rows)}',
        f'- **Rapportsoort:** {"ONVOLLEDIG — geen geldige summary.json gevonden" if incomplete else "samenvatting van opgeslagen benchmarkresultaten"}',
        '- **Reikwijdte:** echte RO-Miyoo PKG-007-hostcode, geen fysiek apparaat, geen Ragnarok-clientassets.',
        '', '## Programmeurs', '',
        '| Model | Pogingen | Verifier groen | Beide reviewers akkoord | Unieke succesvolle taken | Mediane poging (s) |',
        '|---|---:|---:|---:|---:|---:|',
    ]
    for model in ('swift', 'qwen', 'deepseek'):
        trials = [r for r in rows if isinstance(r, dict) and r.get('coder') == model]
        good_tasks = {r.get('task') for r in trials if r.get('status') == 'PASS_REVIEWED'}
        median = round(statistics.median(times[model]), 1) if times[model] else 0
        lines.append(f'| {model} | {len(trials)} | {verified[model]} | {accepted[model]} | {len(good_tasks)} | {median} |')
    lines += ['', '## Status per model', '']
    for model in ('swift', 'qwen', 'deepseek'):
        c = Counter(r.get('status', '?') for r in rows if isinstance(r, dict) and r.get('coder') == model)
        lines.append(f'- **{model}:** ' + (', '.join(f'{k}={v}' for k, v in sorted(c.items())) or 'geen pogingen'))
    lines += ['', '## AI-reviewers', '',
              '| Reviewer | ACCEPT | REJECT | UNCERTAIN | ERROR | Verschillende taaksoorten |',
              '|---|---:|---:|---:|---:|---:|']
    for role in ('qwen', 'gemma', 'swift'):
        c = reviews[role]
        lines.append(f'| {role} | {c["ACCEPT"]} | {c["REJECT"]} | {c["UNCERTAIN"]} | {c["ERROR"]} | {len(reviews_tasks[role])} |')
    lines += ['', '## Voorbeeldkandidaten (geen broncode)', '',
              '| Poging | Programmeur | Taak | Status | Reviewerbesluiten |',
              '|---|---|---|---|---|']
    for x in samples:
        lines.append(f'| {x["id"]} | {x["coder"]} | {x["task"]} | {x["status"]} | {", ".join(x["review"]) or "NOT RUN"} |')
    if not samples:
        lines.append('| — | — | — | Geen kandidaten gevonden | — |')
    lines += ['', '## Interpretatie en beperkingen', '',
              '- Herhalingen van de zes foutklassen tellen als reproduceerbaarheid, **niet** als unieke nieuwe spelverbeteringen.',
              '- ACCEPT op een verifier-goedgekeurde patch bewijst **niet** dat een reviewer defecte patches herkent.',
              '- De cijfers gelden voor deze specifieke Aider-instellingen en geïnstalleerde model-quantisaties.',
              '- Geen automatisch gepubliceerde, gecommitte of samengevoegde patch; hostresultaten zijn geen DEVICE_READY.',
              '- Voor inhoudelijke patchreview zijn de lokaal bewaarde `candidate.patch`-bestanden nodig.',
              '', '## Vervolg', '',
              'Swift 1.5 als enige Aider-programmeur; Qwen2.5-Coder 14B als enige reviewer, maximaal 45 minuten, zes andere PKG-007-tests en een gerichte reviewercontrole.',
              '', '**Voor analyse in ChatGPT:** upload dit Markdown-bestand. Het wordt niet automatisch naar ChatGPT verzonden.',
    ]
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text('\n'.join(lines) + '\n', encoding='utf-8')
    return summary


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--state', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    opt = p.parse_args()
    summary = summarize(opt.state, opt.output)
    print('PREVIOUS_OUTCOME=' + str(summary.get('outcome', 'UNKNOWN')), flush=True)
    print('PREVIOUS_SWIFT_REVIEWED=' + str(summary.get('by_model', {}).get('swift', {}).get('passed_two_reviews', 'UNKNOWN')), flush=True)
    print('PREVIOUS_RESULTS=' + str(opt.output), flush=True)
