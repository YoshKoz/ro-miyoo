#!/usr/bin/env python3
"""Write a new private app ZIP with interoperable UTF-8 names and POSIX modes.

Info-ZIP on the validated Linux host writes UTF-8 bytes without the UTF-8 flag;
Python/other readers then decode Korean asset names as CP437. ZipFile writes
proper UTF-8 flags automatically. No filename guessing or asset renaming.
"""
import argparse
from pathlib import Path
import sys
import zipfile


def package(source, output):
    source=Path(source).absolute();output=Path(output).absolute()
    if not source.is_dir() or source.is_symlink():raise ValueError('regular source directory required')
    if output.is_relative_to(source):raise ValueError('ZIP output must be outside source tree')
    paths=sorted(source.rglob('*'))
    for path in paths:
        if path.is_symlink() or not (path.is_dir() or path.is_file()):raise ValueError('symlink/special package input refused: '+str(path))
        if path.name.startswith('save.dat'):raise ValueError('save file refused in installation package: '+str(path))
    with zipfile.ZipFile(output,'x',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
        for path in paths:archive.write(path,path.relative_to(source).as_posix())
    return len(paths)


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('source');parser.add_argument('output');args=parser.parse_args(argv)
    try:print('package: UTF-8 ZIP entries:',package(args.source,args.output));return 0
    except (ValueError,OSError,zipfile.BadZipFile) as error:print('package: '+str(error),file=sys.stderr);return 1


if __name__=='__main__':sys.exit(main())
