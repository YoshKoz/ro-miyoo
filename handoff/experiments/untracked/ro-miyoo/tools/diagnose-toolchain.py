#!/usr/bin/env python3
from pathlib import Path
import shutil
import subprocess
import re

ROOT = Path(__file__).resolve().parent.parent
COMPILER = "arm-linux-gnueabihf-gcc"
ARCHIVE = "miyoomini-toolchain.tar.xz"

def show(title):
    print(f"\n=== {title} ===")

print("RO-MIYOO TOOLCHAIN DIAGNOSE")
print("Project:", ROOT)

show("ARM compiler")
paths = [
    shutil.which(COMPILER),
    f"/opt/miyoomini-toolchain/usr/bin/{COMPILER}",
    f"/opt/mini/bin/{COMPILER}",
]
found = False
for item in paths:
    if item and Path(item).is_file():
        found = True
        print("FOUND:", item)
        result = subprocess.run(
            [item, "--version"], capture_output=True, text=True
        )
        print((result.stdout or result.stderr).splitlines()[0])
if not found:
    print("NOT FOUND in PATH or standard locations")

show("Toolchain archive")
archive_locations = [
    ROOT / ARCHIVE,
    ROOT / "toolchain" / ARCHIVE,
    Path.home() / "Downloads" / ARCHIVE,
]
archives = [p for p in archive_locations if p.is_file()]
if archives:
    for p in archives:
        print("FOUND:", p, f"({p.stat().st_size:,} bytes)")
else:
    print("NOT FOUND:", ARCHIVE)

show("Project documentation")
pattern = re.compile(
    r"GCC|8\.2|8\.3|miyoomini-toolchain|arm-linux-gnueabihf|download",
    re.I
)
for rel in [
    "toolchain/Dockerfile",
    "toolchain/build-wsl.sh",
    "toolchain/pins.sh",
    "docs/sources.md",
    "docs/progress.md",
    "BUILD.md",
    "THIRD_PARTY.md",
]:
    file = ROOT / rel
    if not file.is_file():
        print("MISSING:", rel)
        continue
    matches = [
        (i, line.strip())
        for i, line in enumerate(
            file.read_text(errors="replace").splitlines(), 1
        )
        if pattern.search(line)
    ]
    print(f"\n--- {rel} ---")
    for number, line in matches[:12]:
        print(f"{number}: {line[:220]}")
    if len(matches) > 12:
        print(f"... {len(matches)-12} more matches")

show("Required source directories")
for rel in [
    "steward/sdl2",
    "steward/mini/lib",
    "steward/prebuilt/640x480",
    "steward/dependency",
]:
    print(("OK      " if (ROOT / rel).is_dir() else "MISSING "), rel)

show("Safety")
print("Read-only diagnosis: no downloads, installations or file modifications.")
