#!/usr/bin/env python3
"""Offline archive interoperability/refusal tests; original synthetic bytes only."""
from pathlib import Path
import os
import tempfile
import unittest
import zipfile
import package_zip as p


class PackageTests(unittest.TestCase):
    def setUp(self):self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name);self.src=self.root/'App';self.src.mkdir()
    def tearDown(self):self.temp.cleanup()
    def test_utf8_names_bytes_modes_and_empty_directories(self):
        (self.src/'빈 폴더').mkdir();file=self.src/'회복a.png';file.write_bytes(b'original fixture pixels');exe=self.src/'launch.sh';exe.write_bytes(b'#!/bin/sh\n');exe.chmod(0o755)
        out=self.root/'app.zip';p.package(self.src,out)
        with zipfile.ZipFile(out) as z:
            self.assertEqual(z.read('회복a.png'),file.read_bytes());self.assertTrue(z.getinfo('회복a.png').flag_bits&0x800)
            self.assertIn('빈 폴더/',z.namelist());self.assertEqual(z.getinfo('launch.sh').external_attr>>16&0o777,0o755)
            dest=self.root/'unpacked';z.extractall(dest)
        self.assertEqual((dest/'회복a.png').read_bytes(),file.read_bytes())
    def test_existing_archive_is_preserved(self):
        out=self.root/'app.zip';out.write_bytes(b'old archive')
        with self.assertRaises(FileExistsError):p.package(self.src,out)
        self.assertEqual(out.read_bytes(),b'old archive')
    def test_symlink_and_save_inputs_are_refused_before_archive_creation(self):
        secret=self.root/'secret';secret.write_bytes(b'private');link=self.src/'link';link.symlink_to(secret)
        out=self.root/'app.zip'
        with self.assertRaises(ValueError):p.package(self.src,out)
        self.assertFalse(out.exists());link.unlink();(self.src/'save.dat.bad-test').write_bytes(b'private')
        with self.assertRaises(ValueError):p.package(self.src,out)
        self.assertFalse(out.exists())
    def test_cannot_archive_into_own_input_tree(self):
        with self.assertRaises(ValueError):p.package(self.src,self.src/'self.zip')
        self.assertFalse((self.src/'self.zip').exists())
    def test_symlink_source_is_refused(self):
        link=self.root/'linked';link.symlink_to(self.src,target_is_directory=True)
        with self.assertRaises(ValueError):p.package(link,self.root/'app.zip')


if __name__=='__main__':unittest.main()
