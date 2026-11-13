#!/usr/bin/env python3
"""Convert the client's UI bitmaps (data/texture/유저인터페이스) to PNG for the engine.

    tools/ro_ui.py <in-dir> <out-dir> [name ...]

RO's UI art is 8-bit palettised BMP with the transparent pixels either at palette index 0 or painted in the key
colour magenta (255, 0, 255); both become alpha 0 here. Files keep their base name, lowercased, under <out-dir>/.
No name arguments converts every .bmp under <in-dir>; each call only rewrites files whose source is newer, so it
is safe to run from tools/ro_assets.sh on every build.

    tools/ro_assets.sh extracts the pieces the engine draws (window frame, tabs, buttons, scrollbar) and calls this.
"""
import sys
from pathlib import Path

from PIL import Image, ImageChops

KEY = (255, 0, 255)


def convert(src: Path, dest: Path) -> None:
    im = Image.open(src)
    rgb = im.convert("RGB")
    rgba = rgb.convert("RGBA")
    # keyed pixels: one channel difference from the key colour, so luminance 0 is exactly the key
    diff = ImageChops.difference(rgb, Image.new("RGB", rgb.size, KEY)).convert("L")
    if diff.getextrema()[0] == 0:
        rgba.putalpha(diff.point(lambda v: 0 if v == 0 else 255))
    elif im.mode == "P" and im.info.get("transparency") is not None:
        # an 8-bit image that marks its transparent pixels in the palette instead
        index = im.info["transparency"]
        rgba.putalpha(im.point(lambda v: 0 if v == index else 255).convert("L"))
    dest.parent.mkdir(parents=True, exist_ok=True)
    rgba.save(dest, optimize=True)


def main() -> int:
    if len(sys.argv) < 3:
        return int(print(__doc__) is None)
    src_dir, out_dir = Path(sys.argv[1]), Path(sys.argv[2])
    names = sys.argv[3:]
    if names:
        srcs = [src_dir / n for n in names]
    else:
        srcs = sorted(src_dir.rglob("*.bmp")) + sorted(src_dir.rglob("*.BMP"))
    n = 0
    for s in srcs:
        if not s.is_file():
            print(f"ro_ui: {s} missing", file=sys.stderr)
            continue
        # keep the source's subdirectories (basic_interface/, menu_icon/) so a name never collides
        d = out_dir / s.relative_to(src_dir).parent / (s.stem.lower() + ".png")
        if d.exists() and d.stat().st_mtime >= s.stat().st_mtime:
            continue
        convert(s, d)
        n += 1
    print(f"ro_ui: {n} bitmap(s) -> {out_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
