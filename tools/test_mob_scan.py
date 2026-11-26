#!/usr/bin/env python3
"""Unit tests for ro_mob_scan.py (pure stdlib)."""

import tempfile
import unittest
from pathlib import Path

from ro_mob_scan import collect_spawns, parse_mob_db_yml, scan_spawn_text


SAMPLE_SPAWN = """\
// Prontera field 08 spawns
prt_fild08,0,0\tmonster\tFabre\t1007,20
prt_fild08,0,0,0,0\tmonster\tPoring\t1002,70,5000,0,0
prt_fild08,0,0,0,0\tmonster\tDrops\t1113,20,5000,0,0
prt_fild08,0,0,0,0%TAB%monster%TAB%Lunatic%TAB%1063,30,5000,0,0
// Ignored map outside slice
gef_fild00,0,0,0,0\tmonster\tChonchon\t1011,40,5000,0,0
// Boss spawn in maze
prt_maze03,0,0,0,0\tboss_monster\tBaphomet\t1039,1,7200000,600000,0
"""

SAMPLE_MOB_DB = """\
Header:
  Type: MOB_DB
Body:
  - Id: 1002
    AegisName: PORING
    Name: Poring
  - Id: 1007
    AegisName: FABRE
    Name: Fabre
  - Id: 1063
    AegisName: LUNATIC
    Name: Lunatic
  - Id: 1113
    AegisName: DROPS
    Name: Drops
  - Id: 1039
    AegisName: BAPHOMET
    Name: Baphomet
"""


class TestMobScan(unittest.TestCase):
    def test_scan_filters_allowed_maps_and_parses_tab_tokens(self) -> None:
        parsed = scan_spawn_text(
            SAMPLE_SPAWN.splitlines(),
            allowed_maps={"prt_fild08", "prt_maze03"},
        )
        self.assertIn("prt_fild08", parsed)
        self.assertIn("prt_maze03", parsed)
        self.assertNotIn("gef_fild00", parsed)
        self.assertEqual(parsed["prt_fild08"][1002]["count"], 70)
        self.assertEqual(parsed["prt_fild08"][1063]["count"], 30)
        # `map,x,y<TAB>monster<...>` (no area) is the common rAthena form.
        self.assertEqual(parsed["prt_fild08"][1007]["count"], 20)
        self.assertTrue(parsed["prt_maze03"][1039]["boss"])

    def test_mob_db_and_collect_spawns(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            spawn_file = root / "prontera.txt"
            spawn_file.write_text(SAMPLE_SPAWN, encoding="utf-8")
            db_file = root / "mob_db.yml"
            db_file.write_text(SAMPLE_MOB_DB, encoding="utf-8")

            mob_db = parse_mob_db_yml(db_file)
            self.assertEqual(mob_db[1002]["aegis_name"], "PORING")
            self.assertEqual(mob_db[1007]["name"], "Fabre")
            self.assertEqual(mob_db[1063]["name"], "Lunatic")

            res = collect_spawns([spawn_file], {"prt_fild08"}, mob_db)
            ids = [m["id"] for m in res["unique_mobs"]]
            self.assertEqual(ids, [1002, 1007, 1063, 1113])
            poring = res["unique_mobs"][0]
            self.assertEqual(poring["aegis_name"], "PORING")
            self.assertEqual(poring["total_amount"], 70)
            self.assertEqual(poring["maps"], ["prt_fild08"])


import contextlib
import io
import json
from ro_mob_scan import DEFAULT_MAPS, main as scan_main

class TestDefaultMapCoverage(unittest.TestCase):
    EXPECTED = (
        'prontera', 'prt_fild01', 'prt_fild02', 'prt_fild03', 'prt_fild04',
        'prt_fild05', 'prt_fild06', 'prt_fild07', 'prt_fild08', 'prt_in',
        'izlude', 'izlude_in', 'prt_church', 'prt_castle', 'prt_fild00', 'prt_fild09',
        'prt_monk', 'prt_gld', 'prt_maze01', 'gef_fild01', 'gef_fild02', 'mjolnir_09',
        'mjolnir_10', 'mjolnir_11', 'moc_fild01',
    )

    def test_default_slice_is_exactly_the_documented_maps(self):
        self.assertEqual(len(DEFAULT_MAPS), 25)
        self.assertEqual(set(DEFAULT_MAPS), set(self.EXPECTED))

    def test_each_slice_map_is_selected_and_external_map_is_excluded(self):
        lines = [f'{name},0,0\tmonster\tFixture\t{2000+i},{i+1}'
                 for i, name in enumerate(self.EXPECTED)]
        lines.append('gef_fild00,0,0\tmonster\tOutside\t9999,99')
        result = scan_spawn_text(lines, set(DEFAULT_MAPS))
        self.assertEqual(set(result), set(self.EXPECTED))
        for i, name in enumerate(self.EXPECTED):
            self.assertEqual(result[name][2000+i]['count'], i+1)
        self.assertNotIn('gef_fild00', result)

    def test_nested_files_aggregate_shared_ids_without_duplicate_map_names(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'nested').mkdir()
            (root/'first.txt').write_text('prontera,0,0\tmonster\tPoring\t1002,2\n', encoding='utf-8')
            (root/'nested/second.txt').write_text(
                'prontera,0,0\tmonster\tPoring\t1002,3\n'
                'izlude,0,0\tboss_monster\tPoring\t1002,7\n', encoding='utf-8')
            result = collect_spawns([root], {'prontera', 'izlude'}, {})
            self.assertEqual(len(result['unique_mobs']), 1)
            mob = result['unique_mobs'][0]
            self.assertEqual(mob['total_amount'], 12)
            self.assertEqual(mob['maps'], ['izlude', 'prontera'])
            self.assertTrue(mob['boss'])
            self.assertEqual(result['maps']['prontera'][1002]['script_names'], ['Poring'])

    def test_cli_defaults_filter_all_default_maps_and_all_maps_is_explicit(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/'spawns.txt'
            rows = [f'{name},0,0\tmonster\tShared\t1002,1' for name in self.EXPECTED]
            rows.append('gef_fild00,0,0\tmonster\tOutside\t9999,4')
            path.write_text('\n'.join(rows), encoding='utf-8')
            capture = io.StringIO()
            with contextlib.redirect_stdout(capture):
                rc = scan_main(['--spawns', str(path), '--format', 'json'])
            self.assertEqual(rc, 0)
            result = json.loads(capture.getvalue())
            self.assertEqual(set(result['maps']), set(self.EXPECTED))
            self.assertEqual(result['unique_mobs'][0]['total_amount'], len(self.EXPECTED))
            capture = io.StringIO()
            with contextlib.redirect_stdout(capture):
                rc = scan_main(['--spawns', str(path), '--format', 'json', '--all-maps'])
            self.assertEqual(rc, 0)
            result = json.loads(capture.getvalue())
            self.assertIn('gef_fild00', result['maps'])
            self.assertEqual([m['id'] for m in result['unique_mobs']], [1002, 9999])

    def test_missing_optional_database_preserves_spawn_identity_and_script_name(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root/'spawns.txt'
            path.write_text('prt_castle,0,0\tmonster\tFixture Mob\t9001,6\n', encoding='utf-8')
            database = parse_mob_db_yml(root/'absent.yml')
            self.assertEqual(database, {})
            result = collect_spawns([path], {'prt_castle'}, database)
            self.assertEqual(result['unique_mobs'], [{
                'id': 9001, 'aegis_name': '', 'name': 'Fixture Mob',
                'total_amount': 6, 'boss': False, 'maps': ['prt_castle'],
            }])


class TestBatchAScannerGuards(unittest.TestCase):
    def cli(self, argv):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            rc = scan_main(argv)
        return rc, out.getvalue(), err.getvalue()

    def test_QA019_overlapping_inputs_count_a_file_once(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp);f = root/'a.txt'
            f.write_text('prontera,0,0\tmonster\tFixture\t1002,2\n')
            result = collect_spawns([root, f, root], {'prontera'}, {})
            self.assertEqual(result['unique_mobs'][0]['total_amount'], 2)

    def test_QA020_missing_or_empty_spawn_input_is_not_success(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp);valid = root/'valid.txt';valid.write_text('prontera,0,0\tmonster\tFixture\t1002,2\n')
            empty = root/'empty';empty.mkdir()
            import os
            special = root/'fifo'
            if hasattr(os, 'mkfifo'): os.mkfifo(special)
            for paths in [[str(root/'missing')], [str(empty)], [str(valid), str(root/'missing')]] + ([[str(special)]] if hasattr(os, 'mkfifo') else []):
                with self.subTest(paths=paths):
                    rc, out, err = self.cli(['--spawns', *paths, '--format', 'json'])
                    self.assertEqual(rc, 77);self.assertEqual(out, '');self.assertIn('BLOCKED', err)

    def test_QA021_conflicting_or_empty_map_selection_is_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            f = Path(tmp)/'s.txt';f.write_text('prontera,0,0\tmonster\tFixture\t1002,2\n')
            for suffix in [['--maps'], ['--maps', 'prontera', '--all-maps']]:
                with self.subTest(suffix=suffix), contextlib.redirect_stderr(io.StringIO()):
                    with self.assertRaises(SystemExit) as err:self.cli(['--spawns', str(f), *suffix])
                    self.assertEqual(err.exception.code, 2)

    def test_QA022_quoted_hash_and_escaped_quote_survive_yaml_comments(self):
        with tempfile.TemporaryDirectory() as tmp:
            f = Path(tmp)/'mob.yml'
            f.write_text('Body:\n  - Id: 1002\n    AegisName: "PORING" # comment\n    Name: "Poring # boss" # comment\n  - Id: 1007\n    AegisName: FABRE\n    Name: \'Soldier\'\'s #1\' # comment\n')
            rows = parse_mob_db_yml(f)
            self.assertEqual(rows[1002]['name'], 'Poring # boss')
            self.assertEqual(rows[1007]['name'], "Soldier's #1")
            self.assertEqual(rows[1002]['aegis_name'], 'PORING')

    def test_QA023_explicit_missing_database_does_not_silently_fallback(self):
        with tempfile.TemporaryDirectory() as tmp:
            f = Path(tmp)/'s.txt';f.write_text('prontera,0,0\tmonster\tFixture\t1002,2\n')
            rc, out, err = self.cli(['--spawns', str(f), '--mob-db', str(f.parent/'missing.yml'), '--format', 'json'])
            self.assertEqual(rc, 77);self.assertEqual(out, '');self.assertIn('BLOCKED', err)
            rc, out, _ = self.cli(['--spawns', str(f), '--format', 'json'])
            self.assertEqual(rc, 0);self.assertEqual(json.loads(out)['unique_mobs'][0]['id'], 1002)


if __name__ == "__main__":
    unittest.main()
