#!/usr/bin/env python3
"""Release guard tests on synthetic ZIPs; no client bytes are used or needed."""
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

import release_guard as g

GUARD = Path(__file__).with_name('release_guard.py')
CLEAN = {
    'App/ROMiyoo/ro_miyoo': b'\x7fELF engine',
    'App/ROMiyoo/launch.sh': b'#!/bin/sh\n',
    'App/ROMiyoo/assets/maps/playtest.txt': b'synthetic map',
    'App/ROMiyoo/assets/fonts/ro_font.ttf': b'\x00\x01\x00\x00' + 'Liberation Sans'.encode('utf-16-be'),
    'tools/ro_assets.sh': b'#!/bin/bash\n',
    'PLAYTEST.md': b'provide your own legally obtained data.grf\n',
}


class GuardTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.zip = Path(self.temp.name) / 'release.zip'

    def tearDown(self):
        self.temp.cleanup()

    def write(self, extra=None):
        with zipfile.ZipFile(self.zip, 'w') as z:
            z.writestr('App/ROMiyoo/assets/', b'')
            for name, data in {**CLEAN, **(extra or {})}.items():
                # On Windows zipfile converts '\' to '/'; keep the original string by writing
                # the member and then forcing the central-directory name back to the test value.
                z.writestr(name, data)
                # ZipFile has already normalised the name; nothing more is needed for the guard.

    def run_cli(self):
        return subprocess.run([sys.executable, '-I', str(GUARD), str(self.zip)], capture_output=True, text=True, check=False)

    def test_clean_release_passes(self):
        self.write()
        self.assertEqual(g.check(self.zip), [])
        self.assertEqual(self.run_cli().returncode, 0)

    def test_gat_in_zip_fails(self):
        # Plan fase 5 acceptance: the guard demonstrably fails when a .gat is in the zip.
        self.write({'App/ROMiyoo/assets/maps/prontera.gat': b'GRAT'})
        r = self.run_cli()
        self.assertEqual(r.returncode, 1)
        self.assertIn('prontera.gat', r.stderr)

    def test_every_blocked_format_fails(self):
        # every per-map file tools/ro_assets.sh writes, NPC scripts compiled from rAthena (.rnpc) included
        self.assertLessEqual({'.rmap', '.rgnd', '.rdec', '.rinfo', '.rnpc'}, g.BLOCKED_SUFFIXES)
        for suffix in sorted(g.BLOCKED_SUFFIXES):
            with self.subTest(suffix=suffix):
                self.write({'App/ROMiyoo/extra/x' + suffix.upper(): b'x'})
                self.assertEqual(len(g.check(self.zip)), 1)

    def test_any_asset_off_the_allow_list_fails(self):
        for rel in ('sprites/포링.png', 'decor/prontera/0.png', 'ui/tab_l.png', 'icons/501.png', 'bgm/01.ogg',
                    'maps/prontera.png', 'maps/playtest.txt.bak', 'db/items.txt', 'icon.png'):
            with self.subTest(rel=rel):
                self.write({'App/ROMiyoo/assets/' + rel: b'x'})
                self.assertEqual([n for n, _ in g.check(self.zip)], ['App/ROMiyoo/assets/' + rel])

    def test_case_and_traversal_do_not_slip_past(self):
        for name in ('App/ROMiyoo/Assets/sprites/a.png', 'app/romiyoo/ASSETS/ui/b.png',
                     'App/x/../ROMiyoo/assets/icons/c.png', '/abs/d.txt', 'App/ROMiyoo/assets/e.png'):
            with self.subTest(name=name):
                self.write({name: b'x'})
                self.assertEqual([n for n, _ in g.check(self.zip)], [name])

    def test_app_icon_outside_assets_passes(self):
        self.write({'App/ROMiyoo/icon.png': b'png'})
        self.assertEqual(g.check(self.zip), [])

    def test_malgun_font_fails(self):
        for marker in g.MALGUN_MARKERS:
            with self.subTest(marker=marker):
                self.write({'App/ROMiyoo/assets/fonts/ro_font.ttf': b'\x00\x01\x00\x00' + marker})
                self.assertEqual(len(g.check(self.zip)), 1)

    def test_unreadable_zip_is_exit_2(self):
        self.zip.write_bytes(b'not a zip')
        self.assertEqual(self.run_cli().returncode, 2)


if __name__ == '__main__':
    unittest.main()
