from pathlib import Path
from PIL import Image

def audit_sprites(assets, mobs):
    rows = []
    errors = []
    not_tested = []
    for mob_id, sprite, mode, drops in mobs:
        stem = Path(sprite).stem
        rspr = assets / "sprites" / f"{sprite}.rspr"
        png = assets / "sprites" / f"{sprite}.png"
        if not rspr.exists() or not png.exists():
            errors.append({"code": "missing_sprite", "detail": f"mob {mob_id} sprite {stem} missing staged files"})
            continue
        try:
            with Image.open(png) as img:
                if img.format != "PNG":
                    raise ValueError("not PNG")
                atlas = img.convert("RGBA")
                alpha = atlas.getchannel("A")
                atlas_w, atlas_h = atlas.size
        except (OSError, ValueError) as e:
            errors.append({"code": "decode_error", "detail": f"mob {mob_id} sprite {stem} decode failed: {e}"})
            continue
        try:
            actions = read_actions(rspr)
        except (OSError, ValueError) as e:
            errors.append({"code": "decode_error", "detail": f"mob {mob_id} sprite {stem} actions failed: {e}"})
            continue
        (aw, ah), action_list = actions
        if (aw, ah) != (atlas_w, atlas_h):
            errors.append({"code": "dimension_mismatch", "detail": f"mob {mob_id} sprite {stem} atlas mismatch"})
            continue
        required_groups = [0]
        if mode & 1:
            required_groups.append(1)
        if mode & 0x80:
            required_groups.append(2)
        checked = 0
        missing_dirs = []
        for g in required_groups:
            for d in range(8):
                idx = g * 8 + d
                if idx >= len(action_list):
                    missing_dirs.append(d)
                    continue
                frames = action_list[idx]
                rendered = False
                for (x, y, w, h) in frames:
                    if w > 0 and h > 0:
                        crop = alpha.crop((x, y, x + w, y + h))
                        if any(p >= 128 for p in crop.getdata()):
                            rendered = True
                            break
                if rendered:
                    checked += 1
                else:
                    missing_dirs.append(d)
        rows.append({"mob": mob_id, "sprite": stem, "directions_checked": checked, "directions_missing": len(missing_dirs)})
        if missing_dirs:
            errors.append({"code": "missing_directions", "detail": f"mob {mob_id} sprite {stem} missing directions {missing_dirs}"})
    return rows, errors, not_tested
