#!/usr/bin/env python3
"""Read-only inventory of a disposable workdir; safe alternative to Git on worker output."""
import hashlib, json, os, stat, sys
from pathlib import Path

def inventory(base):
    root = Path(base)
    if not root.is_dir() or root.is_symlink():
        raise RuntimeError('invalid root')
    result = {}
    for directory, dirs, names in os.walk(root, topdown=True, followlinks=False):
        for name in sorted(dirs + names):
            path = Path(directory) / name
            rel = path.relative_to(root).as_posix()
            if rel == '.git' or rel.startswith('.git/'):
                raise RuntimeError('git metadata in worker directory')
            st = os.lstat(path)
            if stat.S_ISLNK(st.st_mode):
                raise RuntimeError(f'symlink forbidden: {rel}')
            if stat.S_ISDIR(st.st_mode):
                result[rel] = {'type':'dir','mode':stat.S_IMODE(st.st_mode)}
            elif stat.S_ISREG(st.st_mode):
                with open(path, 'rb') as f:
                    digest = hashlib.file_digest(f, 'sha256').hexdigest()
                result[rel] = {'type':'file','mode':stat.S_IMODE(st.st_mode),'size':st.st_size,'sha256':digest}
            else:
                raise RuntimeError(f'special file forbidden: {rel}')
    return result

def main():
    if len(sys.argv) == 4 and sys.argv[1] == '--compare':
        a, b = [json.loads(Path(p).read_text()) for p in sys.argv[2:]]
        if a != b:
            changed = sorted(k for k in set(a)|set(b) if a.get(k) != b.get(k))
            print('FAIL: worker modified paths:', changed[:50]); sys.exit(6)
        print('PASS: identical manifest')
    elif len(sys.argv) == 3:
        Path(sys.argv[2]).write_text(json.dumps(inventory(sys.argv[1]), sort_keys=True, indent=2))
        print('Manifest created outside worker mount')
    else:
        sys.exit('usage: snapshot.py DIR OUT.json | --compare A.json B.json')
if __name__ == '__main__':
    main()
