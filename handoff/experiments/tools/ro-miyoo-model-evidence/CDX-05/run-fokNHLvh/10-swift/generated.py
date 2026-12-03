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
        missing_paths = []
        if not rspr.exists():
            missing_paths.append(str(rspr))
        if not png.exists():
            missing_paths.append(str(png))
        if missing_paths:
            errors.append({"code": "missing_sprite", "detail": f"mob {mob_id} sprite {stem} missing staged files: {', '.join(missing_paths)}"})
            not_tested.append(mob_id)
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
            not_tested.append(mob_id)
            continue
        try:
            actions = read_actions(rspr)
        except (OSError, ValueError) as e:
            errors.append({"code": "decode_error", "detail": f"mob {mob_id} sprite {stem} actions failed: {e}"})
            not_tested.append(mob_id)
            continue
        (aw, ah), action_list = actions
        if (aw, ah) != (atlas_w, atlas_h):
            errors.append({"code": "dimension_mismatch", "detail": f"mob {mob_id} sprite {stem} atlas mismatch"})
            not_tested.append(mob_id)
            continue
        required_groups = [0]
        if mode & 1:
            required_groups.append(1)
        if mode & 0x80:
            required_groups.append(2)
        group_names = {0: "idle", 1: "move", 2: "attack"}
        directions_checked = 0
        missing_dirs = []
        for g in required_groups:
            for d in range(8):
                idx = g * 8 + d
                directions_checked += 1
                if idx >= len(action_list):
                    missing_dirs.append((group_names[g], d))
                    continue
                frames = action_list[idx]
                rendered = False
                for (x, y, w, h) in frames:
                    if w > 0 and h > 0:
                        crop = alpha.crop((x, y, x + w, y + h))
                        if crop.getextrema()[1] >= 128:
                            rendered = True
                            break
                if rendered:
                    pass
                else:
                    missing_dirs.append((group_names[g], d))
        rows.append({"mob": mob_id, "sprite": stem, "directions_checked": directions_checked, "directions_missing": len(missing_dirs)})
        if missing_dirs:
            detail_parts = [f"{g} {d}" for g, d in missing_dirs]
            errors.append({"code": "missing_directions", "detail": f"mob {mob_id} sprite {stem} missing directions {', '.join(detail_parts)}"})
    return rows, errors, not_tested
